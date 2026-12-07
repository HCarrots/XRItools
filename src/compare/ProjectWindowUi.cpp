#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QLineEdit>
#include <QMenu>
#include <QProgressBar>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QUndoStack>
#include <array>
#include <cmath>

using namespace compare::ui;

namespace compare {
namespace {
QHBoxLayout *row(QWidget *parent = nullptr) {
    auto *layout = new QHBoxLayout(parent);
    layout->setContentsMargins(0, 0, 0, 0);
    return layout;
}

QLabel *readout(QWidget *parent, const char *id) {
    auto *label = named(new QLabel(parent), id);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QFormLayout *form(QWidget *page = nullptr) {
    auto *layout = new QFormLayout(page);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    return layout;
}

QIcon swatch(QColor color) {
    QPixmap image(14, 14);
    image.fill(color);
    return QIcon(image);
}
}

ProjectWindow::ProjectWindow(QWidget *parent, Relaunch relaunch, const QString &language)
    : QMainWindow(parent), settings_(QSettings::IniFormat, QSettings::UserScope, "XRItools", "XRICompare"),
      relaunch_(std::move(relaunch)), language_(language) {
    resize(1280, 800);
    setMinimumSize(1024, 640);
    setAcceptDrops(true);
    autosave_ = new QTimer(this);
    autosave_->setInterval(500);
    autosave_->setSingleShot(true);
    connect(autosave_, &QTimer::timeout, this, [this] { save(); });
    busyDelay_ = new QTimer(this);
    busyDelay_->setInterval(200);
    busyDelay_->setSingleShot(true);
    connect(busyDelay_, &QTimer::timeout, this, [this] { progress_->show(); });
    undo_ = new QUndoStack(this);
    undo_->setUndoLimit(100);
    connect(undo_, &QUndoStack::canUndoChanged, this, [this](bool canUndo) { undoHint_->setVisible(canUndo); });

    const auto validWidth = [this](const char *key, int fallback) {
        return std::clamp(settings_.value(key, fallback).toInt(), 180, 480);
    };
    leftWidth_ = validWidth("compare/layout/leftWidth", 240);
    rightWidth_ = validWidth("compare/layout/rightWidth", 300);
    viewMode_ = std::clamp(settings_.value("compare/layout/view", 0).toInt(), 0, 3);
    overview_ = viewMode_ == 3;
    pages_ = new QStackedWidget(this);
    pages_->addWidget(startup());
    pages_->addWidget(editor());
    setCentralWidget(pages_);
    setupStatus();
    setupShortcuts();
    restoreGeometry(settings_.value("compare/layout/geometry").toByteArray());
    leftCollapsed_ = settings_.value("compare/layout/leftCollapsed", false).toBool();
    rightCollapsed_ = settings_.value("compare/layout/rightCollapsed", false).toBool();
    if (!settings_.contains("compare/recentProjects")) {
        const QSettings previous(QSettings::NativeFormat, QSettings::UserScope, "XRItools", "XRICompare");
        settings_.setValue("compare/recentProjects", previous.value("compare/recentProjects"));
    }
    connect(recentMenu_, &QMenu::aboutToShow, this, &ProjectWindow::updateRecent);
    connect(recentStartup_, &QMenu::aboutToShow, this, &ProjectWindow::updateRecent);
    updateRecent();
    qApp->installEventFilter(this);
    title();
}

QWidget *ProjectWindow::commands() {
    auto *bar = new QWidget(this);
    auto *layout = row(bar);
    projectName_ = readout(bar, "ProjectNameLabel");
    auto font = projectName_->font();
    font.setBold(true);
    projectName_->setFont(font);
    projectName_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    savedState_ = readout(bar, "SavedStateLabel");

    projectButton_ = button(bar, "ProjectMenu", tr("项目"), "folder-open");
    auto *menu = new QMenu(projectButton_);
    projectButton_->setPopupMode(QToolButton::InstantPopup);
    projectButton_->setMenu(menu);
    const auto action = [this](QMenu *parent, const char *id, const QString &text, auto task) {
        auto *entry = named(parent->addAction(text), id);
        connect(entry, &QAction::triggered, this, task);
        return entry;
    };
    action(menu, "ProjectNew", tr("新建"), [this] { startProject(); })->setShortcut(QKeySequence::New);
    action(menu, "ProjectOpen", tr("打开…"), [this] { chooseProject(); })->setShortcut(QKeySequence::Open);
    recentMenu_ = menu->addMenu(tr("最近项目"));
    action(menu, "ProjectSaveAs", tr("另存为…"), [this] { save(true); })->setShortcut(QKeySequence::Save);
    settingsAction_ = action(menu, "ProjectSettings", tr("项目设置…"), [this] { showProjectSettings(); });
    settingsAction_->setShortcut(QKeySequence("Ctrl+Shift+S"));
    menu->addSeparator();
    auto *panels = menu->addMenu(tr("侧栏"));
    for (const bool left : {true, false}) {
        auto *toggle = action(panels, left ? "ToggleNavigation" : "ToggleInspector",
                              left ? tr("能区组导航") : tr("检查器"), [this, left] { togglePanel(left); });
        toggle->setCheckable(true);
        connect(panels, &QMenu::aboutToShow, this, [this, toggle, left] {
            toggle->setChecked(!(left ? leftCollapsed_ : rightCollapsed_));
        });
    }
    auto *languages = named(menu->addMenu(tr("语言")), "LanguageMenu");
    auto *choices = new QActionGroup(languages);
    for (const auto &code : {QStringLiteral("zh_CN"), QStringLiteral("en")}) {
        // Language names are written in their own language so either can be recognized.
        auto *entry = languages->addAction(code == "zh_CN" ? QStringLiteral("简体中文") : QStringLiteral("English"));
        entry->setObjectName("Language_" + code);
        entry->setCheckable(true);
        entry->setChecked(code == language_);
        entry->setData(code);
        choices->addAction(entry);
    }
    connect(choices, &QActionGroup::triggered, this, [this, choices](QAction *entry) {
        if (entry->data().toString() != language_ && !restartForLanguage(entry->data().toString()))
            for (auto *option : choices->actions())
                option->setChecked(option->data().toString() == language_);
    });
    // These two shortcuts are also provided on the empty page. Keep one binding each.
    for (auto *entry : menu->actions())
        if (!entry->shortcut().isEmpty())
            addAction(entry);

    addGroupButton_ = button(bar, "AddGroupButton", tr("能区组"), "plus");
    connect(addGroupButton_, &QToolButton::clicked, this, &ProjectWindow::addGroup);
    addButton_ = button(bar, "AddSpectra", tr("添加谱"), "layers");
    addButton_->setPopupMode(QToolButton::InstantPopup);
    auto *add = new QMenu(addButton_);
    action(add, "AddFromFiles", tr("从文件…"), [this] { chooseFiles(false); });
    action(add, "AddFromDirectory", tr("从文件夹…"), [this] { chooseFiles(true); });
    addButton_->setMenu(add);

    exportButton_ = button(bar, "ExportMenu", tr("导出"), "download");
    exportButton_->setPopupMode(QToolButton::InstantPopup);
    auto *exports = new QMenu(exportButton_);
    action(exports, "ExportImageAction", tr("当前组图像…"), [this] { exportCurrent(ExportScope::Image); });
    action(exports, "ExportDataAction", tr("当前组数据…"), [this] { exportCurrent(ExportScope::Data); });
    action(exports, "ExportGroupsAction", tr("全部能区组…"), [this] { exportCurrent(ExportScope::Groups); });
    action(exports, "ExportOverviewAction", tr("概览图…"), [this] { exportCurrent(ExportScope::Overview); });
    exportButton_->setMenu(exports);
    layout->addWidget(projectButton_);
    layout->addWidget(projectName_, 1);
    layout->addWidget(savedState_);
    layout->addSpacing(layout->spacing());
    layout->addWidget(addGroupButton_);
    layout->addWidget(addButton_);
    layout->addWidget(exportButton_);
    return bar;
}

QWidget *ProjectWindow::startup() {
    auto *page = named(new QWidget(this), "EmptyState");
    auto *outer = new QVBoxLayout(page);
    auto *actions = row();
    const auto create = [&](const char *id, const QString &text, const QString &symbol) {
        auto *item = named(new QPushButton(icon(symbol), text, page), id);
        item->setMinimumSize(146, 44);
        actions->addWidget(item);
        return item;
    };
    auto *newProject = create("NewProject", tr("新建项目"), "plus");
    auto *open = create("OpenProject", tr("打开项目"), "folder-open");
    auto *recent = create("RecentProjects", tr("最近项目"), "layers");
    recentStartup_ = new QMenu(recent);
    recent->setMenu(recentStartup_);
    auto *heading = new QLabel("XRICompare", page);
    heading->setFont(UiTheme::font(22));
    outer->addStretch();
    outer->addWidget(heading, 0, Qt::AlignCenter);
    auto *box = new QWidget(page);
    box->setLayout(actions);
    outer->addWidget(box, 0, Qt::AlignCenter);
    outer->addStretch();
    connect(newProject, &QPushButton::clicked, this, &ProjectWindow::startProject);
    connect(open, &QPushButton::clicked, this, &ProjectWindow::chooseProject);
    return page;
}

QWidget *ProjectWindow::editor() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->addWidget(commands());
    splitter_ = named(new QSplitter(Qt::Horizontal, page), "CompareSplitter");
    splitter_->setChildrenCollapsible(false);
    layout->addWidget(splitter_, 1);

    leftPanel_ = named(new QWidget(splitter_), "GroupNavigation");
    auto *left = new QVBoxLayout(leftPanel_);
    left->setContentsMargins(0, 0, 0, 0);
    auto *nav = named(new OrderedList(leftPanel_), "GroupList");
    groups_ = nav;
    groups_->setMinimumWidth(142);
    groups_->setTextElideMode(Qt::ElideMiddle);
    groups_->setContextMenuPolicy(Qt::CustomContextMenu);
    groups_->setAccessibleName(tr("能区组"));
    left->addWidget(groups_);
    nav->reorder = [this](const QStringList &ids, const QString &target, bool after) { reorder(true, ids, target, after); };
    connect(groups_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (!updating_ && item)
            enterGroup(item->data(Qt::UserRole).toString(), false);
    });
    connect(groups_, &QListWidget::customContextMenuRequested, this, &ProjectWindow::groupContext);

    workspace_ = new QWidget(splitter_);
    auto *center = new QVBoxLayout(workspace_);
    center->setContentsMargins(0, 0, 0, 0);
    auto *tools = row();
    view_ = named(new QComboBox(workspace_), "ViewModeSelector");
    view_->addItems({tr("叠加"), tr("瀑布"), tr("比值"), tr("概览")});
    view_->setAccessibleName(tr("视图"));
    tools->addWidget(view_);
    step_ = number(workspace_, "WaterfallOffset");
    step_->setAccessibleName(tr("瀑布间距"));
    step_->setToolTip(step_->accessibleName());
    step_->setMaximumWidth(92);
    tools->addWidget(step_);
    reference_ = named(new QComboBox(workspace_), "RatioReference");
    reference_->setAccessibleName(tr("参考谱"));
    reference_->setToolTip(reference_->accessibleName());
    reference_->setMinimumContentsLength(8);
    reference_->setMaximumWidth(145);
    reference_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    tools->addWidget(reference_);
    tools->addStretch();
    autoScale_ = named(new QCheckBox(tr("自动量程"), workspace_), "AutoScale");
    auto *reset = button(workspace_, "ResetView", tr("复位视图"), "rotate-ccw", true);
    log_ = named(new QCheckBox(tr("对数"), workspace_), "LogY");
    grid_ = named(new QCheckBox(tr("网格"), workspace_), "Grid");
    for (auto *widget : {static_cast<QWidget *>(autoScale_), static_cast<QWidget *>(reset),
                         static_cast<QWidget *>(log_), static_cast<QWidget *>(grid_)})
        tools->addWidget(widget);
    center->addLayout(tools);
    connect(view_, &QComboBox::currentIndexChanged, this, &ProjectWindow::setViewMode);
    connect(step_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        updateGroup("waterfall", [value](EnergyGroup &entry) { entry.comparison.offset = value; });
    });
    connect(reference_, &QComboBox::currentIndexChanged, this, [this] {
        const auto id = reference_->currentData().toString();
        updateGroup("reference", [id](EnergyGroup &entry) { entry.comparison.reference = id; });
    });
    connect(reset, &QToolButton::clicked, this, &ProjectWindow::resetView);
    connect(autoScale_, &QCheckBox::toggled, this, [this](bool enabled) {
        if (updating_ || !group())
            return;
        if (enabled) {
            resetView();
        } else {
            canvas_->lockView();
            session().view = canvas_->view();
        }
    });
    connect(log_, &QCheckBox::toggled, this, [this](bool enabled) {
        if (updating_ || !group())
            return;
        if (enabled && group()->plot.yRange && group()->plot.yRange->low <= 0) {
            loadView();
            feedback(tr("对数 Y 的下限须大于零。"), true);
            return;
        }
        session().view.reset();
        updateGroup("log", [enabled](EnergyGroup &entry) { entry.plot.logY = enabled; });
    });
    connect(grid_, &QCheckBox::toggled, this, [this](bool enabled) {
        updateGroup("grid", [enabled](EnergyGroup &entry) { entry.plot.grid = enabled; });
    });

    auto *chips = named(new OrderedList(workspace_), "SeriesBar");
    seriesBar_ = chips;
    chips->setViewMode(QListView::IconMode);
    chips->setFlow(QListView::LeftToRight);
    chips->setWrapping(true);
    chips->setResizeMode(QListView::Adjust);
    chips->setMovement(QListView::Static);
    chips->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    chips->setMinimumHeight(34);
    chips->setMaximumHeight(66);
    chips->setContextMenuPolicy(Qt::CustomContextMenu);
    chips->setAccessibleName(tr("系列"));
    chips->reorder = [this](const QStringList &ids, const QString &target, bool after) { reorder(false, ids, target, after); };
    chips->select = [this](QListWidgetItem *item, Qt::KeyboardModifiers modifiers) {
        selectSeries(item ? item->data(Qt::UserRole).toString() : QString{}, modifiers);
    };
    chips->installEventFilter(this);
    center->addWidget(chips);
    connect(chips, &QListWidget::itemSelectionChanged, this, [this] {
        if (updating_ || !group())
            return;
        auto &state = session();
        QStringList ids;
        for (const auto *item : seriesBar_->selectedItems())
            ids.append(item->data(Qt::UserRole).toString());
        state.selected.removeIf([&ids](const QString &id) { return !ids.contains(id); });
        for (const auto &id : ids)
            if (!state.selected.contains(id))
                state.selected.append(id);
        if (seriesBar_->currentItem())
            state.anchor = seriesBar_->currentItem()->data(Qt::UserRole).toString();
        selectionChanged();
    });
    connect(chips, &QListWidget::customContextMenuRequested, this, &ProjectWindow::seriesContext);

    views_ = new QStackedWidget(workspace_);
    center->addWidget(views_, 1);
    auto *plot = new QWidget(views_);
    auto *plotStack = new QStackedLayout(plot);
    plotStack->setStackingMode(QStackedLayout::StackAll);
    canvas_ = new RootCanvas(plot);
    plotStack->addWidget(canvas_);
    emptyPlot_ = readout(plot, "EmptyGroupHint");
    emptyPlot_->setText(tr("拖入 spectrum_data.txt 或点击「添加谱」"));
    emptyPlot_->setAlignment(Qt::AlignCenter);
    emptyPlot_->setWordWrap(true);
    emptyPlot_->setAttribute(Qt::WA_TransparentForMouseEvents);
    plotStack->addWidget(emptyPlot_);
    plotStack->setCurrentWidget(emptyPlot_);
    views_->addWidget(plot);
    overviewGrid_ = named(new QWidget(views_), "OverviewView");
    new QGridLayout(overviewGrid_);
    views_->addWidget(overviewGrid_);
    connect(canvas_, &RootCanvas::seriesClicked, this, &ProjectWindow::selectSeries);
    connect(canvas_, &RootCanvas::cursorMoved, this, [this](const QString &text) { cursor_->setText(text); });
    connect(canvas_, &RootCanvas::viewChanged, this, [this] {
        if (group()) {
            session().view = canvas_->view();
            loadView();
        }
    });
    connect(canvas_, &RootCanvas::resetRequested, this, &ProjectWindow::resetView);
    connect(canvas_, &RootCanvas::bandPreview, this, [this](RootCanvas::Band band, Range range) {
        if (const auto *active = group()) {
            auto preview = *active;
            setBand(preview, band, range);
            canvas_->setData(preview, prepare(preview, files_));
            bandLabels_[band]->setText(tr("%1 – %2 eV").arg(range.low, 0, 'g', 10).arg(range.high, 0, 'g', 10));
            if (band == RootCanvas::Window && preview.normalization.mode == NormalizationMode::Area)
                for (const auto &curve : canvas_->curves())
                    if (std::isfinite(curve.normalized.area)) {
                        groupArea_->setText(tr("A = %1").arg(curve.normalized.area, 0, 'g', 5));
                        break;
                    }
        }
    });
    connect(canvas_, &RootCanvas::bandCommitted, this, [this](RootCanvas::Band band, Range range) {
        setBandValue(band, range, true);
    });
    connect(canvas_, &RootCanvas::bandEditRequested, this, &ProjectWindow::editBand);
    connect(canvas_, &RootCanvas::bandStepped, this, &ProjectWindow::moveBand);

    auto *right = named(new QScrollArea(splitter_), "Inspector");
    rightPanel_ = right;
    right->setMinimumWidth(170);
    right->setWidgetResizable(true);
    inspector_ = new QStackedWidget;
    inspector_->addWidget(groupPanel());
    inspector_->addWidget(seriesPanel());
    right->setWidget(inspector_);
    splitter_->setStretchFactor(1, 1);
    for (int i = 1; i <= 2; ++i) {
        splitter_->handle(i)->setToolTip(i == 1 ? tr("双击折叠能区组导航") : tr("双击折叠检查器"));
        splitter_->handle(i)->installEventFilter(this);
    }
    return page;
}

QWidget *ProjectWindow::groupPanel() {
    auto *panel = named(new QWidget, "GroupInspector");
    auto *layout = new QVBoxLayout(panel);
    auto *basic = form();
    layout->addLayout(basic);
    groupName_ = named(new QLineEdit(panel), "GroupName");
    basic->addRow(tr("名称"), groupName_);
    bandLabels_[RootCanvas::Window] = readout(panel, "WindowLabel");
    bandLabels_[RootCanvas::Window]->setFocusPolicy(Qt::StrongFocus);
    bandLabels_[RootCanvas::Window]->installEventFilter(this);
    bandLabels_[RootCanvas::Window]->setToolTip(tr("双击色带精确输入。按 ↑ / ↓ 微调。"));
    basic->addRow(tr("窗口"), bandLabels_[RootCanvas::Window]);
    mode_ = named(new QComboBox(panel), "GroupNormalizationMode");
    mode_->addItems({tr("无"), tr("面积"), tr("峰值"), tr("边跃")});
    basic->addRow(tr("归一化"), mode_);
    groupArea_ = readout(panel, "AreaValueLabel");
    basic->addRow(groupArea_);
    percent_ = named(new QCheckBox(tr("百分比显示"), panel), "PercentDisplay");
    basic->addRow(percent_);
    groupImportWarning_ = readout(panel, "GroupImportWarning");
    groupImportWarning_->setWordWrap(true);
    basic->addRow(groupImportWarning_);

    auto *modeLabel = basic->labelForField(mode_);
    const auto showNormalization = [this, modeLabel](bool visible) {
        mode_->parentWidget()->setProperty("expandedSettings", !visible);
        mode_->setVisible(visible);
        modeLabel->setVisible(visible);
        percent_->setVisible(visible && mode_->currentIndex() == int(NormalizationMode::Area));
    };
    auto *advanced = disclosure(layout, "AdvancedGroupBox", tr("高级"), [this, panel, showNormalization](bool visible) {
        auto *axes = panel->findChild<QWidget *>("AxesGroupBox");
        if (visible && axes && !axes->isHidden())
            emit panel->findChild<QLabel *>("AxesGroupBoxToggle")->linkActivated("activate");
        showNormalization(!visible && (!axes || axes->isHidden()));
    });
    auto *details = form(advanced);
    automaticWindow_ = named(new QCheckBox(tr("随谱线确定窗口"), advanced), "AutomaticWindow");
    details->addRow(automaticWindow_);
    bandLabels_[RootCanvas::PreEdge] = readout(advanced, "PreEdgeWindowLabel");
    bandLabels_[RootCanvas::Baseline] = readout(advanced, "BaselineWindowLabel");
    for (int i = 1; i < 3; ++i) {
        bandLabels_[i]->setFocusPolicy(Qt::StrongFocus);
        bandLabels_[i]->installEventFilter(this);
    }
    details->addRow(tr("前边区"), bandLabels_[RootCanvas::PreEdge]);
    baseline_ = named(new QCheckBox(tr("扣除基线"), advanced), "BaselineEnabled");
    details->addRow(baseline_);
    details->addRow(tr("基线窗口"), bandLabels_[RootCanvas::Baseline]);
    overrideCount_ = readout(advanced, "LegacyOverrides");
    overrideCount_->setWordWrap(true);
    details->addRow(overrideCount_);

    auto *axes = disclosure(layout, "AxesGroupBox", tr("轴"), [panel, advanced, showNormalization](bool visible) {
        if (visible && !advanced->isHidden())
            emit panel->findChild<QLabel *>("AdvancedGroupBoxToggle")->linkActivated("activate");
        showNormalization(!visible && advanced->isHidden());
    });
    auto *axis = form(axes);
    xRange_ = named(new QLineEdit(axes), "XRange");
    yRange_ = named(new QLineEdit(axes), "YRange");
    for (auto *field : {xRange_, yRange_})
        field->setPlaceholderText(tr("自动 · 下限, 上限"));
    axis->addRow(tr("X 量程"), xRange_);
    axis->addRow(tr("Y 量程"), yRange_);
    invert_ = named(new QCheckBox(tr("反转 X"), axes), "InvertX");
    axis->addRow(invert_);
    figureWidth_ = named(new QComboBox(axes), "FigureWidth");
    figureWidth_->addItems({QStringLiteral("3.4 in"), QStringLiteral("7 in"), tr("自定义")});
    axis->addRow(tr("图宽"), figureWidth_);
    customWidth_ = number(axes, "CustomFigureWidth", 30, 400, 2);
    customWidth_->setSuffix(" mm");
    axis->addRow(customWidth_);
    layout->addStretch();

    connect(groupName_, &QLineEdit::editingFinished, this, [this] {
        const auto name = groupName_->text().trimmed();
        if (name.isEmpty() && group())
            groupName_->setText(group()->name);
        else if (group() && name != group()->name)
            updateGroup("groupName", [name](EnergyGroup &entry) { entry.name = name; });
    });
    connect(mode_, &QComboBox::currentIndexChanged, this, [this](int index) {
        updateGroup("mode", [index](EnergyGroup &entry) { entry.normalization.mode = NormalizationMode(index); });
    });
    connect(percent_, &QCheckBox::toggled, this, [this](bool set) {
        updateGroup("percent", [set](EnergyGroup &entry) { entry.normalization.percent = set; });
    });
    connect(baseline_, &QCheckBox::toggled, this, [this](bool set) {
        updateGroup("baseline", [set](EnergyGroup &entry) { entry.normalization.baselineEnabled = set; });
    });
    connect(automaticWindow_, &QCheckBox::toggled, this, [this](bool set) {
        updateGroup("automaticWindow", [set](EnergyGroup &entry) { entry.autoWindow = set; });
    });
    connect(invert_, &QCheckBox::toggled, this, [this](bool set) {
        updateGroup("invert", [set](EnergyGroup &entry) { entry.plot.invertX = set; });
    });
    connect(xRange_, &QLineEdit::editingFinished, this, [this] { updateAxis(true); });
    connect(yRange_, &QLineEdit::editingFinished, this, [this] { updateAxis(false); });
    connect(figureWidth_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (updating_ || !group())
            return;
        const auto values = std::array<double, 3>{86.36, 177.8, 100.};
        updateGroup("figureWidth", [index, values](EnergyGroup &entry) { entry.widthMm = values[index]; });
        if (index == 2)
            customWidth_->setFocus();
    });
    connect(customWidth_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        updateGroup("figureWidth", [value](EnergyGroup &entry) { entry.widthMm = value; });
    });
    return panel;
}

QWidget *ProjectWindow::seriesPanel() {
    auto *panel = named(new QWidget, "SeriesInspector");
    auto *layout = new QVBoxLayout(panel);
    auto *basic = form();
    layout->addLayout(basic);
    seriesName_ = named(new QLineEdit(panel), "SeriesLabel");
    channel_ = named(new QComboBox(panel), "SeriesChannel");
    channel_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    channel_->setMinimumContentsLength(10);
    color_ = link(panel, "SeriesColor", tr("选择颜色"));
    auto *palette = new QWidget(color_, Qt::Popup);
    auto *paletteLayout = new QHBoxLayout(palette);
    const QStringList colors{tr("黑"), tr("红"), tr("蓝"), tr("绿"), tr("品红"), tr("橙"), tr("青")};
    for (int index = 0; index < colors.size(); ++index) {
        auto *choice = new QToolButton(palette);
        choice->setIcon(swatch(RootStyle::color(index)));
        choice->setToolTip(colors[index]);
        choice->setAccessibleName(colors[index]);
        choice->setObjectName("SeriesColor" + QString::number(index));
        paletteLayout->addWidget(choice);
        connect(choice, &QToolButton::clicked, this, [this, index, palette] {
            palette->hide();
            updateSeries("color", [index](SpectrumSeries &entry, int order) {
                entry.colorKey = RootStyle::color(index + order).name();
            });
        });
    }
    connect(color_, &QLabel::linkActivated, palette, [this, palette] {
        palette->adjustSize();
        palette->move(color_->mapToGlobal(QPoint(color_->width() - palette->width(), color_->height())));
        palette->show();
        if (auto *first = palette->findChild<QToolButton *>("SeriesColor0"))
            first->setFocus();
    });
    basic->addRow(tr("名称"), seriesName_);
    basic->addRow(tr("通道"), channel_);
    basic->addRow(tr("颜色"), color_);
    offset_ = number(panel, "SeriesOffset");
    basic->addRow(tr("偏移"), offset_);
    visible_ = named(new QCheckBox(tr("显示系列"), panel), "SeriesVisible");
    basic->addRow(visible_);

    auto *channelLabel = basic->labelForField(channel_);
    auto *style = disclosure(layout, "SeriesStyle", tr("线型"), [this, channelLabel](bool visible) {
        channel_->setVisible(!visible);
        channelLabel->setVisible(!visible);
    });
    auto *detail = form(style);
    marker_ = named(new QComboBox(style), "SeriesMarker");
    const QStringList markers{"none", "circle", "square", "triangle", "diamond", "cross", "plus"};
    const QStringList markerNames{tr("无"), tr("圆"), tr("方"), tr("三角"), tr("菱形"), tr("叉"), tr("十字")};
    for (int i = 0; i < markers.size(); ++i)
        marker_->addItem(markerNames[i], markers[i]);
    width_ = number(style, "SeriesWidth", 1, 3, 0);
    width_->setSingleStep(1);
    scale_ = number(style, "SeriesScale");
    detail->addRow(tr("标记"), marker_);
    detail->addRow(tr("线宽"), width_);
    detail->addRow(tr("倍率"), scale_);

    source_ = link(panel, "SeriesPath", {});
    source_->setWordWrap(true);
    connect(source_, &QLabel::linkActivated, this, [this] {
        const auto path = source_->property("path").toString();
        if (!QFileInfo(path).isFile()) {
            feedback(tr("源文件缺失。"), true);
            return;
        }
#ifdef Q_OS_WIN
        QProcess::startDetached("explorer.exe", {"/select," + QDir::toNativeSeparators(path)});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
    });
    coverage_ = readout(panel, "SeriesCoverage");
    seriesArea_ = readout(panel, "SeriesArea");
    seriesError_ = readout(panel, "SeriesError");
    seriesError_->setWordWrap(true);
    layout->addWidget(source_);
    reloadSource_ = link(panel, "ReloadSource", tr("重新加载"));
    connect(reloadSource_, &QLabel::linkActivated, this, &ProjectWindow::reloadSource);
    layout->addWidget(reloadSource_);
    layout->addWidget(coverage_);
    layout->addWidget(seriesArea_);
    layout->addWidget(seriesError_);
    layout->addStretch();

    connect(seriesName_, &QLineEdit::editingFinished, this, [this] {
        const auto name = seriesName_->text().trimmed();
        if (selected().size() != 1 || name.isEmpty())
            return;
        for (const auto &entry : group()->series)
            if (entry.id == selected().front() && entry.displayName == name)
                return;
        updateSeries("seriesName", [name](SpectrumSeries &entry, int) { entry.displayName = name; });
    });
    connect(channel_, &QComboBox::currentIndexChanged, this, [this] {
        if (updating_ || selected().size() != 1)
            return;
        const auto id = selected().front();
        const auto name = channel_->currentText();
        const auto &entries = group()->series;
        const auto entry = std::find_if(entries.cbegin(), entries.cend(), [&id](const auto &series) { return series.id == id; });
        if (entry == entries.cend() || name.isEmpty())
            return;
        for (const auto &other : entries)
            if (other.id != id && other.sourcePath == entry->sourcePath && other.channel == name) {
                controls();
                feedback(tr("该文件和通道已在组中。"), true);
                return;
            }
        const auto quantity = quantityFor(name);
        if (!quantity.isEmpty())
            for (const auto &other : entries)
                if (other.id != id && other.source && !other.source->quantity.isEmpty() && other.source->quantity != quantity) {
                    controls();
                    feedback(tr("请在导入清单中确认混用不同的列语义。"), true);
                    return;
                }
        updateSeries("channel", [this, name, quantity](SpectrumSeries &series, int) {
            series.channel = name;
            if (series.source) {
                series.source->quantity = quantity;
                series.source->contentSha256 = fingerprint(files_.value(series.dataKey()), name);
            }
        });
    });
    connect(marker_, &QComboBox::currentIndexChanged, this, [this] {
        const auto marker = marker_->currentData().toString();
        updateSeries("marker", [marker](SpectrumSeries &entry, int) { entry.marker = marker; });
    });
    const auto setVisibility = [this](int state) {
        if (state == Qt::PartiallyChecked)
            return;
        const bool set = state == Qt::Checked;
        updateSeries("visible", [set](SpectrumSeries &entry, int) { entry.visible = set; });
    };
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    connect(visible_, &QCheckBox::checkStateChanged, this, setVisibility);
#else
    connect(visible_, &QCheckBox::stateChanged, this, setVisibility);
#endif
    const auto bind = [this](QDoubleSpinBox *field, const char *key, double SpectrumSeries::*member) {
        connect(field, &QDoubleSpinBox::valueChanged, this, [this, key, member](double value) {
            updateSeries(key, [member, value](SpectrumSeries &entry, int) { entry.*member = value; });
        });
    };
    bind(width_, "width", &SpectrumSeries::lineWidth);
    bind(offset_, "offset", &SpectrumSeries::offset);
    bind(scale_, "scale", &SpectrumSeries::scale);
    return panel;
}

void ProjectWindow::setupStatus() {
    cursor_ = readout(this, "CursorReadout");
    summary_ = readout(this, "SeriesSummary");
    selectedArea_ = readout(this, "SelectedAreaValue");
    undoHint_ = readout(this, "UndoHint");
    undoHint_->setText(tr("Ctrl+Z 撤销"));
    undoHint_->hide();
    feedback_ = readout(this, "OperationStatus");
    feedback_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    progress_ = named(new QProgressBar(this), "LoadProgress");
    progress_->setMaximumWidth(125);
    progress_->hide();
    retry_ = link(this, "RetrySave", tr("重试"));
    retry_->hide();
    problemLink_ = link(this, "ProblemsIndicator", tr("问题"));
    problemLink_->hide();
    auto *status = statusBar();
    status->addWidget(cursor_);
    status->addWidget(feedback_, 1);
    status->addPermanentWidget(progress_);
    status->addPermanentWidget(summary_);
    status->addPermanentWidget(selectedArea_);
    status->addPermanentWidget(undoHint_);
    status->addPermanentWidget(retry_);
    status->addPermanentWidget(problemLink_);
    auto *popup = new QWidget(this, Qt::Popup);
    popup->resize(460, 245);
    auto *inside = new QVBoxLayout(popup);
    problems_ = named(new QListWidget(popup), "ProblemList");
    inside->addWidget(problems_);
    connect(problemLink_, &QLabel::linkActivated, this, &ProjectWindow::showProblems);
    connect(retry_, &QLabel::linkActivated, this, [this] { save(); });
    const auto open = [this, popup](QListWidgetItem *item) {
        const auto index = item->data(Qt::UserRole).toInt();
        if (index >= 0 && index < issues_.size()) {
            popup->hide();
            locate(issues_[index]);
        }
    };
    connect(problems_, &QListWidget::itemActivated, this, open);
    connect(problems_, &QListWidget::itemClicked, this, open);
}

void ProjectWindow::setupShortcuts() {
    const auto bind = [this](const QKeySequence &key, auto task) {
        auto *shortcut = new QShortcut(key, this);
        connect(shortcut, &QShortcut::activated, this, task);
    };
    bind(QKeySequence(Qt::Key_Insert), [this] {
        if (!project_)
            startProject();
        if (!busy_)
            addButton_->showMenu();
    });
    bind(QKeySequence(Qt::Key_Delete), [this] {
        if (groups_->hasFocus())
            deleteGroups();
        else
            removeSeries();
    });
    bind(QKeySequence("Ctrl+D"), [this] { copySeries(); });
    bind(QKeySequence::Undo, [this] { if (!busy_) undo_->undo(); });
    bind(QKeySequence("Ctrl+Y"), [this] { if (!busy_) undo_->redo(); });
    bind(QKeySequence(Qt::Key_F), [this] { if (group() && !overview_) autoScale_->toggle(); });
    bind(QKeySequence(Qt::Key_L), [this] { if (group() && !overview_) log_->toggle(); });
    bind(QKeySequence(Qt::Key_G), [this] { if (group() && !overview_) grid_->toggle(); });
    for (int i = 0; i < 4; ++i)
        bind(QKeySequence(Qt::Key_1 + i), [this, i] { if (group()) view_->setCurrentIndex(i); });
}
} // namespace compare
