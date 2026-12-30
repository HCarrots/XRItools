#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QActionGroup>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QMenu>
#include <QProgressBar>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QUndoStack>
#include <algorithm>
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

ProjectWindow::ProjectWindow(QWidget *parent, Relaunch relaunch, const QString &language, Presentation presentation)
    : QMainWindow(parent), settings_(QSettings::IniFormat, QSettings::UserScope,
                                   presentation == Presentation::Embedded ? "XRI" : "XRItools",
                                   presentation == Presentation::Embedded ? "XRI" : "XRICompare"),
      relaunch_(std::move(relaunch)), language_(language), embedded_(presentation == Presentation::Embedded) {
    if (embedded_) {
        setWindowFlags(Qt::Widget);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    } else {
        resize(1280, 800);
        setMinimumSize(1024, 640);
    }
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
    // In previous releases the fourth entry was the overview.
    const auto legacyView = settings_.value("compare/layout/view", 0).toInt();
    viewMode_ = std::clamp(settings_.value("compare/layout/viewIndex", legacyView == 3 ? overviewIndex : legacyView).toInt(),
                           0, overviewIndex);
    overview_ = viewMode_ == overviewIndex;
    pages_ = new QStackedWidget(this);
    pages_->addWidget(embedded_ ? new QWidget : startup());
    pages_->addWidget(editor());
    setCentralWidget(pages_);
    setupStatus();
    setupShortcuts();
    if (!embedded_)
        restoreGeometry(settings_.value("compare/layout/geometry").toByteArray());
    leftCollapsed_ = settings_.value("compare/layout/leftCollapsed", false).toBool();
    rightCollapsed_ = settings_.value("compare/layout/rightCollapsed", false).toBool();
    if (!embedded_) {
        if (!settings_.contains("compare/recentProjects")) {
            const QSettings previous(QSettings::NativeFormat, QSettings::UserScope, "XRItools", "XRICompare");
            settings_.setValue("compare/recentProjects", previous.value("compare/recentProjects"));
        }
        connect(recentMenu_, &QMenu::aboutToShow, this, &ProjectWindow::updateRecent);
        connect(recentStartup_, &QMenu::aboutToShow, this, &ProjectWindow::updateRecent);
        updateRecent();
    }
    qApp->installEventFilter(this);
    title();
}

QWidget *ProjectWindow::commands() {
    auto *bar = new QWidget(this);
    auto *layout = row(bar);
    projectName_ = readout(bar, embedded_ ? "ComparisonContext" : "ProjectNameLabel");
    auto font = projectName_->font();
    font.setBold(true);
    projectName_->setFont(font);
    projectName_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    savedState_ = readout(bar, "SavedStateLabel");

    projectButton_ = embedded_ ? button(bar, "CompareViewMenu", tr("侧栏"), "sliders-horizontal")
                               : button(bar, "ProjectMenu", tr("项目"), "folder-open");
    auto *menu = new QMenu(projectButton_);
    projectButton_->setPopupMode(QToolButton::InstantPopup);
    projectButton_->setMenu(menu);
    const auto action = [this](QMenu *parent, const char *id, const QString &text, auto task) {
        auto *entry = named(parent->addAction(text), id);
        connect(entry, &QAction::triggered, this, task);
        return entry;
    };
    if (!embedded_) {
        action(menu, "ProjectNew", tr("新建"), [this] { startProject(); })->setShortcut(QKeySequence::New);
        action(menu, "ProjectOpen", tr("打开…"), [this] { chooseProject(); })->setShortcut(QKeySequence::Open);
        recentMenu_ = menu->addMenu(tr("最近项目"));
        action(menu, "ProjectSaveAs", tr("另存为…"), [this] { save(true); })->setShortcut(QKeySequence::Save);
        settingsAction_ = action(menu, "ProjectSettings", tr("项目设置…"), [this] { showProjectSettings(); });
        settingsAction_->setShortcut(QKeySequence("Ctrl+Shift+S"));
        menu->addSeparator();
    }
    auto *panels = embedded_ ? menu : menu->addMenu(tr("侧栏"));
    for (const bool left : {true, false}) {
        auto *toggle = action(panels, left ? "ToggleNavigation" : "ToggleInspector",
                              left ? (embedded_ ? tr("能区导航") : tr("能区组导航")) : tr("检查器"),
                              [this, left] { togglePanel(left); });
        toggle->setCheckable(true);
        connect(panels, &QMenu::aboutToShow, this, [this, toggle, left] {
            toggle->setChecked(!(left ? leftCollapsed_ : rightCollapsed_));
        });
    }
    if (!embedded_) {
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
    }
    // These two shortcuts are also provided on the empty page. Keep one binding each.
    for (auto *entry : menu->actions())
        if (!entry->shortcut().isEmpty())
            addAction(entry);

    addGroupButton_ = button(bar, "AddGroupButton", embedded_ ? tr("能区") : tr("能区组"), "plus");
    connect(addGroupButton_, &QToolButton::clicked, this, &ProjectWindow::addGroup);
    addButton_ = button(bar, "AddSpectra", tr("添加谱"), "layers");
    addButton_->setPopupMode(QToolButton::InstantPopup);
    auto *add = new QMenu(addButton_);
    if (embedded_)
        action(add, "AddFromSamples", tr("谱线浏览器"), [this] { emit sampleSpectraRequested(); });
    action(add, "AddFromFiles", tr("从文件…"), [this] { chooseFiles(false); });
    action(add, "AddFromDirectory", tr("从文件夹…"), [this] { chooseFiles(true); });
    if (embedded_) {
        add->addSeparator();
        action(add, "AddLegacyComparison", tr("导入旧版比较文件…"), [this] { chooseProject(); });
    }
    addButton_->setMenu(add);

    exportButton_ = button(bar, "ExportMenu", tr("导出"), "download");
    exportButton_->setPopupMode(QToolButton::InstantPopup);
    auto *exports = new QMenu(exportButton_);
    action(exports, "ExportImageAction", (embedded_ ? tr("当前能区图像…") : tr("当前组图像…")),
           [this] { exportCurrent(ExportScope::Image); });
    action(exports, "ExportDataAction", (embedded_ ? tr("当前能区数据…") : tr("当前组数据…")),
           [this] { exportCurrent(ExportScope::Data); });
    action(exports, "ExportGroupsAction", (embedded_ ? tr("全部能区…") : tr("全部能区组…")),
           [this] { exportCurrent(ExportScope::Groups); });
    action(exports, "ExportOverviewAction", tr("概览图…"), [this] { exportCurrent(ExportScope::Overview); });
    exportButton_->setMenu(exports);
    layout->addWidget(projectButton_);
    layout->addWidget(projectName_, 1);
    layout->addWidget(savedState_);
    layout->addSpacing(layout->spacing());
    if (embedded_) {
        auto *samples = button(bar, "CompareSampleResults", tr("谱线浏览器"), "chart-line");
        connect(samples, &QToolButton::clicked, this, &ProjectWindow::sampleSpectraRequested);
        layout->addWidget(samples);
    }
    layout->addWidget(addGroupButton_);
    layout->addWidget(addButton_);
    layout->addWidget(exportButton_);
    return bar;
}

void ProjectWindow::installSampleBrowser(QWidget *browser) {
    Q_ASSERT(embedded_ && browser);
    auto *placeholder = pages_->widget(0);
    pages_->removeWidget(placeholder);
    delete placeholder;
    pages_->insertWidget(0, browser);
    pages_->setCurrentWidget(browser);
}

bool ProjectWindow::browsingSamples() const {
    return embedded_ && pages_->currentIndex() == 0;
}

QWidget *ProjectWindow::startup() {
    auto *page = named(new QWidget(this), "EmptyState");
    auto *outer = new QVBoxLayout(page);
    auto *content = new QFrame(page);
    auto *body = new QVBoxLayout(content);
    body->setSpacing(14);
    auto *heading = new QLabel(QStringLiteral("XRICompare"), content);
    heading->setFont(UiTheme::font(22));
    auto *actions = row();
    const auto create = [&](const char *id, const QString &text, const QString &symbol) {
        auto *item = named(new QPushButton(icon(symbol), text, content), id);
        item->setMinimumSize(146, 44);
        actions->addWidget(item);
        return item;
    };
    body->addWidget(heading, 0, Qt::AlignCenter);
    auto *newProject = create("NewProject", tr("新建项目"), "plus");
    auto *open = create("OpenProject", tr("打开项目"), "folder-open");
    auto *recent = create("RecentProjects", tr("最近项目"), "layers");
    recentStartup_ = new QMenu(recent);
    recent->setMenu(recentStartup_);
    connect(newProject, &QPushButton::clicked, this, &ProjectWindow::startProject);
    connect(open, &QPushButton::clicked, this, &ProjectWindow::chooseProject);
    body->addLayout(actions);
    const auto hint = tr("也可直接拖入 XRI 结果文件夹或谱线文件");
    body->addWidget(new QLabel(hint, content), 0, Qt::AlignCenter);
    outer->addStretch();
    outer->addWidget(content, 0, Qt::AlignCenter);
    outer->addStretch();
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
    groups_->setAccessibleName(embedded_ ? tr("能区") : tr("能区组"));
    left->addWidget(groups_, 2);
    browserPanel_ = seriesBrowser();
    left->addWidget(browserPanel_, 3);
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
    view_->addItems({tr("叠加"), tr("瀑布"), tr("比值"), tr("差谱"), tr("概览")});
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
    connect(chips, &QListWidget::customContextMenuRequested, this, [this](QPoint p) { seriesContext(seriesBar_, p); });

    views_ = new QStackedWidget(workspace_);
    center->addWidget(views_, 1);
    auto *plot = new QWidget(views_);
    auto *plotStack = new QStackedLayout(plot);
    plotStack->setStackingMode(QStackedLayout::StackAll);
    canvas_ = new RootCanvas(plot);
    plotStack->addWidget(canvas_);
    emptyPlot_ = readout(plot, "EmptyGroupHint");
    emptyPlot_->setText(tr("拖入结果文件夹或点击「添加谱」"));
    emptyPlot_->setAlignment(Qt::AlignCenter);
    emptyPlot_->setWordWrap(true);
    emptyPlot_->setAttribute(Qt::WA_TransparentForMouseEvents);
    plotStack->addWidget(emptyPlot_);
    plotStack->setCurrentWidget(emptyPlot_);
    views_->addWidget(plot);
    auto *overview = named(new QScrollArea(views_), "OverviewScroll");
    overview->setWidgetResizable(true);
    overview->setFrameShape(QFrame::NoFrame);
    overviewGrid_ = named(new QWidget, "OverviewView");
    new QGridLayout(overviewGrid_);
    overview->setWidget(overviewGrid_);
    views_->addWidget(overview);
    previewCanvas_ = named(new RootCanvas(views_), "ImportPreview");
    views_->addWidget(previewCanvas_);
    connect(previewCanvas_, &RootCanvas::resetRequested, this, [this] { previewCanvas_->setView({}); });
    connect(previewCanvas_, &RootCanvas::cursorMoved, this, [this](const QString &text) { cursor_->setText(text); });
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
            updateBandReadouts(preview);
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
    right->setWidgetResizable(true);
    inspector_ = new QStackedWidget;
    inspector_->addWidget(groupPanel());
    inspector_->addWidget(seriesPanel());
    previewDetails_ = readout(inspector_, "ImportPreviewDetails");
    previewDetails_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    previewDetails_->setMargin(10);
    previewDetails_->setWordWrap(true);
    inspector_->addWidget(previewDetails_);
    right->setWidget(inspector_);
    // A narrow splitter from an older layout must not crop the SG order or
    // the energy field. The inspector can still be collapsed completely.
    const int margins = 2 * right->frameWidth() + right->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    right->setMinimumWidth(std::clamp(inspector_->minimumSizeHint().width() + margins, 288, 360));
    splitter_->setStretchFactor(1, 1);
    for (int i = 1; i <= 2; ++i) {
        splitter_->handle(i)->setToolTip(
            i == 1 ? (embedded_ ? tr("双击折叠能区导航") : tr("双击折叠能区组导航")) : tr("双击折叠检查器"));
        splitter_->handle(i)->installEventFilter(this);
    }
    return page;
}

QWidget *ProjectWindow::seriesBrowser() {
    auto *panel = named(new QWidget(leftPanel_), "SeriesBrowser");
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    browserCount_ = readout(panel, "SeriesBrowserCount");
    layout->addWidget(browserCount_);
    seriesFilter_ = named(new QLineEdit(panel), "SeriesFilter");
    seriesFilter_->setPlaceholderText(tr("搜索谱名、晶体或扫描号  Ctrl+F"));
    seriesFilter_->setClearButtonEnabled(true);
    layout->addWidget(seriesFilter_);
    auto *actions = row();
    actions->setSpacing(3);
    const auto action = [actions, panel](const char *id, const QString &text) {
        auto *item = named(new QToolButton(panel), id);
        item->setText(text);
        item->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        actions->addWidget(item);
        return item;
    };
    isolate_ = action("ShowOnlySelected", tr("只看选中"));
    isolate_->setToolTip(tr("Ctrl 或 Shift 多选。按 Ctrl+A 选择搜索结果。"));
    showAll_ = action("ShowAllSeries", tr("显示全部"));
    sortQ_ = action("SortByQ", tr("按 q 排序"));
    sortQ_->setToolTip(tr("按晶体平均 q 从小到大排列，缺少 q 的谱排在末尾。"));
    layout->addLayout(actions);
    seriesList_ = named(new QListWidget(panel), "SeriesList");
    seriesList_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    seriesList_->setContextMenuPolicy(Qt::CustomContextMenu);
    seriesList_->setTextElideMode(Qt::ElideMiddle);
    seriesList_->setUniformItemSizes(true);
    seriesList_->setAccessibleName(tr("系列"));
    layout->addWidget(seriesList_);
    connect(seriesFilter_, &QLineEdit::textChanged, this, &ProjectWindow::filterSeries);
    connect(seriesFilter_, &QLineEdit::returnPressed, this, [this] {
        seriesList_->setFocus();
        seriesList_->selectAll();
    });
    connect(isolate_, &QToolButton::clicked, this, [this] { showOnlySelected(false); });
    connect(showAll_, &QToolButton::clicked, this, [this] { showOnlySelected(true); });
    connect(sortQ_, &QToolButton::clicked, this, &ProjectWindow::sortByMomentum);
    connect(seriesList_, &QListWidget::customContextMenuRequested, this, [this](QPoint p) { seriesContext(seriesList_, p); });
    connect(seriesList_, &QListWidget::itemSelectionChanged, this, [this] {
        if (updating_ || !group())
            return;
        auto &state = session();
        state.selected.clear();
        for (auto *item : seriesList_->selectedItems())
            if (!item->isHidden())
                state.selected.append(item->data(Qt::UserRole).toString());
        state.anchor = state.selected.value(0);
        const QSignalBlocker block(seriesBar_);
        for (int i = 0; i < seriesBar_->count(); ++i) {
            auto *item = seriesBar_->item(i);
            item->setSelected(state.selected.contains(item->data(Qt::UserRole).toString()));
        }
        selectionChanged();
    });
    connect(seriesList_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (updating_ || !group())
            return;
        const auto id = item->data(Qt::UserRole).toString();
        const bool visible = item->checkState() == Qt::Checked;
        updateGroup("visible/" + id, [id, visible](EnergyGroup &entry) {
            for (auto &series : entry.series)
                if (series.id == id)
                    series.visible = visible;
        });
    });
    panel->hide();
    return panel;
}

QWidget *ProjectWindow::groupPanel() {
    auto *panel = named(new QWidget, "GroupInspector");
    auto *layout = new QVBoxLayout(panel);
    auto *basic = form();
    layout->addLayout(basic);
    groupName_ = named(new QLineEdit(panel), "GroupName");
    basic->addRow(tr("名称"), groupName_);
    groupTitle_ = named(new QLineEdit(panel), "GroupTitle");
    groupTitle_->setClearButtonEnabled(true);
    groupTitle_->setToolTip(tr("用于屏幕和导出的英文标题。清空可恢复自动标题，能区名称不变。"));
    basic->addRow(tr("英文标题"), groupTitle_);
    palette_ = named(new QComboBox(panel), "GroupPalette");
    palette_->setIconSize(QSize(68, 14));
    palette_->setPlaceholderText(tr("自定义"));
    palette_->setToolTip(tr("将配色应用到当前能区的所有谱。可用 Ctrl+Z 撤销。"));
    const QStringList paletteNames{tr("蓝红"), tr("青紫"), tr("蓝橙"), tr("经典")};
    for (int i = 0; i < paletteNames.size(); ++i) {
        QPixmap samples(68, 14);
        samples.fill(Qt::transparent);
        QPainter brush(&samples);
        for (int k = 0; k < 5; ++k)
            brush.fillRect(k * 14, 1, 12, 12, RootStyle::seriesColor(k, SeriesPalette(i)));
        brush.end();
        palette_->addItem(QIcon(samples), paletteNames[i]);
    }
    basic->addRow(tr("配色"), palette_);
    connect(palette_, &QComboBox::activated, this, [this](int index) {
        updateGroup("palette", [index](EnergyGroup &entry) {
            entry.palette = SeriesPalette(index);
            for (qsizetype i = 0; i < entry.series.size(); ++i)
                entry.series[i].colorKey = RootStyle::seriesColor(i, entry.palette).name();
        });
    });
    bandLabels_[RootCanvas::Window] = readout(panel, "WindowLabel");
    basic->addRow(tr("窗口"), bandLabels_[RootCanvas::Window]);
    auto *normalization = new QGroupBox(tr("归一化"), panel);
    basic->addRow(normalization);
    normalizationForm_ = form(normalization);
    mode_ = new QButtonGroup(normalization);
    auto *options = new QGridLayout;
    const auto addMode = [&](NormalizationMode mode, const char *name, const QString &text, int r, int c) {
        auto *option = named(new QRadioButton(text, normalization), name);
        mode_->addButton(option, int(mode));
        options->addWidget(option, r, c, 1, r >= 2 ? 2 : 1);
        return option;
    };
    addMode(NormalizationMode::Area, "NormalizeArea", tr("面积"), 0, 0);
    addMode(NormalizationMode::Peak, "NormalizePeak", tr("峰值"), 0, 1);
    addMode(NormalizationMode::EdgeJump, "NormalizeEdgeJump", tr("0–1（跳高）"), 1, 0)
        ->setToolTip(tr("扣除边前直线，再除以边后与边前拟合曲线在 E₀ 处的高度差。峰值可以超过 1。"));
    addMode(NormalizationMode::None, "NormalizeNone", tr("无"), 1, 1);
    addMode(NormalizationMode::EdgeStep, "NormalizeLegacyPreEdge",
            (embedded_ ? tr("除以边前均值（旧版）") : tr("除以边前均值（旧项目）")), 2, 0);
    addMode(NormalizationMode::MeanJump, "NormalizeLegacyMeanJump", tr("均值差（旧版）"), 3, 0);
    normalizationForm_->addRow(options);
    groupArea_ = readout(normalization, "AreaValueLabel");
    normalizationForm_->addRow(groupArea_);
    percent_ = named(new QCheckBox(tr("百分比显示"), normalization), "PercentDisplay");
    normalizationForm_->addRow(percent_);
    bandLabels_[RootCanvas::PreEdge] = readout(normalization, "PreEdgeWindowLabel");
    bandLabels_[RootCanvas::PostEdge] = readout(normalization, "PostEdgeWindowLabel");
    normalizationForm_->addRow(tr("边前"), bandLabels_[RootCanvas::PreEdge]);
    normalizationForm_->addRow(tr("边后"), bandLabels_[RootCanvas::PostEdge]);
    for (auto band : {RootCanvas::PreEdge, RootCanvas::PostEdge}) {
        auto *label = bandLabels_[band];
        auto palette = label->palette();
        palette.setColor(QPalette::WindowText, RootCanvas::bandColor(band));
        label->setPalette(palette);
    }
    edgeEnergy_ = named(new QLineEdit(normalization), "EdgeEnergy");
    edgeEnergy_->setPlaceholderText(tr("自动 · 逐条谱"));
    edgeEnergy_->setClearButtonEnabled(true);
    edgeEnergy_->setToolTip(tr("留空时在两区之间逐条寻找最大上升斜率。输入数值可为整组固定 E₀，使用平移后的能量。"));
    normalizationForm_->addRow(tr("E₀ (eV)"), edgeEnergy_);
    postOrder_ = named(new QComboBox(normalization), "PostEdgeOrder");
    postOrder_->addItem(tr("自动"), -1);
    for (int order = 0; order <= 2; ++order)
        postOrder_->addItem(postOrderName(order), order);
    postOrder_->setToolTip(tr("拟合扣除边前直线后的强度。自动按边后区宽度选阶，低于 30 eV 用常数，低于 300 eV 用一次，其余用二次。"));
    normalizationForm_->addRow(tr("边后拟合"), postOrder_);
    jumpStatus_ = readout(normalization, "EdgeJumpStatus");
    jumpStatus_->setWordWrap(true);
    normalizationForm_->addRow(jumpStatus_);
    inspectFits_ = named(new QPushButton(tr("查看原谱与拟合…"), normalization), "InspectEdgeFits");
    normalizationForm_->addRow(inspectFits_);
    connect(inspectFits_, &QPushButton::clicked, this, &ProjectWindow::showEdgeFits);
    resetEdges_ = link(normalization, "ResetEdgeWindows", tr("恢复默认边前、边后区间"));
    normalizationForm_->addRow(resetEdges_);
    connect(resetEdges_, &QLabel::linkActivated, this, [this] {
        updateGroup("resetEdges", [](EnergyGroup &entry) {
            entry.normalization.preEdge.reset();
            entry.normalization.postEdge.reset();
        });
    });
    groupImportWarning_ = readout(panel, "GroupImportWarning");
    groupImportWarning_->setWordWrap(true);
    basic->addRow(groupImportWarning_);

    auto *advanced = disclosure(layout, "AdvancedGroupBox", tr("高级"), [panel, normalization](bool visible) {
        auto *axes = panel->findChild<QWidget *>("AxesGroupBox");
        if (visible && axes && !axes->isHidden())
            emit panel->findChild<QLabel *>("AxesGroupBoxToggle")->linkActivated("activate");
        normalization->setVisible(!visible && (!axes || axes->isHidden()));
    });
    auto *details = advancedForm_ = form(advanced);
    automaticWindow_ = named(new QCheckBox(tr("随谱线确定窗口"), advanced), "AutomaticWindow");
    details->addRow(automaticWindow_);
    larchSampling_ = named(new QCheckBox(tr("按 Larch 取点"), advanced), "LarchSampling");
    larchSampling_->setToolTip(tr("下限取不高于它的最近采样点，上限取最近采样点并排除该点。清除勾选时两端均包含。"));
    details->addRow(larchSampling_);
    connect(larchSampling_, &QCheckBox::toggled, this, [this](bool enabled) {
        updateGroup("larchSampling", [enabled](EnergyGroup &entry) { entry.normalization.larchSampling = enabled; });
    });
    bandLabels_[RootCanvas::Baseline] = readout(advanced, "BaselineWindowLabel");
    for (auto *label : bandLabels_) {
        label->setFocusPolicy(Qt::StrongFocus);
        label->setCursor(Qt::PointingHandCursor);
        label->setToolTip(tr("双击数值或色带精确输入。按 ↑ / ↓ 微调。"));
        label->installEventFilter(this);
    }
    baseline_ = named(new QCheckBox(tr("扣除基线"), advanced), "BaselineEnabled");
    details->addRow(baseline_);
    details->addRow(tr("基线窗口"), bandLabels_[RootCanvas::Baseline]);
    overrideCount_ = readout(advanced, "LegacyOverrides");
    overrideCount_->setWordWrap(true);
    details->addRow(overrideCount_);

    auto *axes = disclosure(layout, "AxesGroupBox", tr("轴"), [panel, advanced, normalization](bool visible) {
        if (visible && !advanced->isHidden())
            emit panel->findChild<QLabel *>("AdvancedGroupBoxToggle")->linkActivated("activate");
        normalization->setVisible(!visible && advanced->isHidden());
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
    connect(groupTitle_, &QLineEdit::editingFinished, this, [this] {
        if (updating_ || !group() || !groupTitle_->isModified())
            return;
        const auto text = groupTitle_->text().simplified();
        if (!validFigureText(text)) {
            controls();
            feedback(tr("标题请用英文，或清空以自动命名。"), true);
            return;
        }
        if (text != group()->figure.title)
            updateGroup("figureTitle", [text](EnergyGroup &entry) { entry.figure.title = text; });
    });
    connect(mode_, &QButtonGroup::idToggled, this, [this](int index, bool checked) {
        if (checked)
            updateGroup("mode", [index](EnergyGroup &entry) {
                auto &n = entry.normalization;
                // Older mean-jump projects often had an independent, hand-picked
                // pre-edge baseline. Reuse its interval on the explicit upgrade.
                if (NormalizationMode(index) == NormalizationMode::EdgeJump && n.baselineEnabled
                    && (n.mode == NormalizationMode::MeanJump || !n.preEdge)
                    && n.baseline.high < n.postRange(entry.window).low)
                    n.preEdge = n.baseline;
                n.mode = NormalizationMode(index);
            });
    });
    connect(postOrder_, &QComboBox::currentIndexChanged, this, [this] {
        const int order = postOrder_->currentData().toInt();
        updateGroup("postOrder", [order](EnergyGroup &entry) {
            entry.normalization.postOrder = order < 0 ? std::nullopt : std::optional<int>(order);
        });
    });
    connect(edgeEnergy_, &QLineEdit::editingFinished, this, [this] {
        if (updating_ || !group() || !edgeEnergy_->isModified())
            return;
        const auto text = edgeEnergy_->text().trimmed();
        const auto &n = group()->normalization;
        std::optional<double> value;
        if (!text.isEmpty()) {
            bool ok = false;
            value = text.toDouble(&ok);
            if (!ok || !std::isfinite(*value) || *value <= n.preRange(group()->window).high
                || *value >= n.postRange(group()->window).low) {
                edgeEnergy_->setText(n.e0 ? QString::number(*n.e0, 'g', 12) : QString{});
                feedback(tr("请输入边前区和边后区之间的 E₀，或清空以自动确定。"), true);
                return;
            }
        }
        edgeEnergy_->setModified(false);
        if (value != n.e0)
            updateGroup("edgeEnergy", [value](EnergyGroup &entry) { entry.normalization.e0 = value; });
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
    basic->setRowWrapPolicy(QFormLayout::WrapLongRows);
    layout->addLayout(basic);
    seriesName_ = named(new QLineEdit(panel), "SeriesLabel");
    legendName_ = named(new QLineEdit(panel), "SeriesLegend");
    legendName_->setClearButtonEnabled(true);
    legendName_->setToolTip(tr("用于屏幕和导出的英文图例。清空可恢复自动名称，原始数据名称不变。"));
    channel_ = named(new QComboBox(panel), "SeriesChannel");
    channel_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    channel_->setMinimumContentsLength(10);
    color_ = link(panel, "SeriesColor", tr("选择颜色"));
    auto *palette = new QWidget(color_, Qt::Popup);
    auto *paletteLayout = new QHBoxLayout(palette);
    const QStringList colors{tr("蓝"), tr("红"), tr("青"), tr("紫"), tr("金"), tr("品红"), tr("深灰")};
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
    auto *other = named(new QPushButton(tr("自定义…"), palette), "CustomSeriesColor");
    paletteLayout->addWidget(other);
    connect(other, &QPushButton::clicked, this, [this, palette] {
        palette->hide();
        QColor initial(Qt::black);
        for (const auto &series : group()->series)
            if (selected().contains(series.id)) {
                initial = QColor(series.colorKey);
                break;
            }
        const auto chosen = QColorDialog::getColor(initial, this, tr("选择颜色"));
        if (chosen.isValid())
            updateSeries("color", [chosen](SpectrumSeries &entry, int) { entry.colorKey = chosen.name(); });
    });
    connect(color_, &QLabel::linkActivated, palette, [this, palette] {
        palette->adjustSize();
        palette->move(color_->mapToGlobal(QPoint(color_->width() - palette->width(), color_->height())));
        palette->show();
        if (auto *first = palette->findChild<QToolButton *>("SeriesColor0"))
            first->setFocus();
    });
    basic->addRow(tr("名称"), seriesName_);
    basic->addRow(tr("英文图例"), legendName_);
    basic->addRow(tr("通道"), channel_);
    basic->addRow(tr("颜色"), color_);
    offset_ = number(panel, "SeriesOffset");
    basic->addRow(tr("纵向偏移"), offset_);
    energyShift_ = number(panel, "SeriesEnergyShift", -1e6, 1e6, 5);
    energyShift_->setSingleStep(.1);
    energyShift_->setSuffix(" eV");
    energyShift_->setToolTip(tr("给所选谱线的能量加上此值，可将相对能量对齐到实验能量轴。"));
    basic->addRow(tr("能量平移"), energyShift_);
    smoothing_ = named(new QComboBox(panel), "SeriesSmoothing");
    smoothing_->addItem(tr("关闭"), 0);
    for (int window = 5; window <= 51; window += 2)
        smoothing_->addItem(tr("SG · %1 点").arg(window), window);
    smoothingOrder_ = named(new QComboBox(panel), "SeriesSmoothingOrder");
    smoothingOrder_->addItem(tr("二阶"), 2);
    smoothingOrder_->addItem(tr("三阶"), 3);
    for (auto *box : {smoothing_, smoothingOrder_}) {
        box->setPlaceholderText(tr("混合"));
        box->setToolTip(tr("Savitzky–Golay 局部多项式平滑，仅作用于所选谱线，在归一化之前执行。导出保留原始值。"));
    }
    auto *smoothingRow = new QHBoxLayout;
    smoothingRow->setSpacing(4);
    smoothingRow->addWidget(smoothing_, 3);
    smoothingRow->addWidget(smoothingOrder_, 2);
    basic->addRow(tr("平滑"), smoothingRow);
    connect(smoothing_, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (i >= 0)
            updateSeries("smoothing", [points = smoothing_->itemData(i).toInt()](SpectrumSeries &entry, int) {
                entry.smoothingWindow = points;
            });
    });
    connect(smoothingOrder_, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (i >= 0)
            updateSeries("smoothingOrder", [degree = smoothingOrder_->itemData(i).toInt()](SpectrumSeries &entry, int) {
                entry.smoothingOrder = degree;
            });
    });
    originalPoints_ = named(new QCheckBox(tr("叠加原始点"), panel), "SeriesOriginalPoints");
    originalPoints_->setToolTip(tr("在叠加图和瀑布图上显示平滑前的数据点，与平滑曲线共用基线和归一化系数。"));
    basic->addRow(originalPoints_);
    connect(originalPoints_, &QCheckBox::clicked, this, [this](bool checked) {
        updateSeries("showOriginalPoints", [checked](SpectrumSeries &entry, int) {
            entry.showOriginalPoints = checked;
        });
    });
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
    seriesDetails_ = readout(panel, "SeriesDetails");
    seriesDetails_->setWordWrap(true);
    seriesArea_ = readout(panel, "SeriesArea");
    seriesError_ = readout(panel, "SeriesError");
    seriesError_->setWordWrap(true);
    layout->addWidget(source_);
    reloadSource_ = link(panel, "ReloadSource", tr("重新加载"));
    connect(reloadSource_, &QLabel::linkActivated, this, &ProjectWindow::reloadSource);
    layout->addWidget(reloadSource_);
    layout->addWidget(seriesDetails_);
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
    connect(legendName_, &QLineEdit::editingFinished, this, [this] {
        if (updating_ || !group() || selected().size() != 1 || !legendName_->isModified())
            return;
        const auto text = legendName_->text().simplified();
        if (!validFigureText(text)) {
            controls();
            feedback(tr("图例请用英文，或清空以自动命名。"), true);
            return;
        }
        updateSeries("legend", [text](SpectrumSeries &entry, int) { entry.legend = text; });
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
                feedback((embedded_ ? tr("该文件和通道已在当前能区。") : tr("该文件和通道已在组中。")), true);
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
            if (series.source) {
                auto &src = *series.source;
                if (src.detectorGroup.isEmpty() && src.crystal.isEmpty()) {
                    const auto file = QFileInfo(src.path).fileName();
                    if (file.compare("spectrum_data.txt", Qt::CaseInsensitive) == 0) {
                        const QString previous = src.module.isEmpty() ? QString{} : " · " + src.module;
                        const auto next = moduleFor(name);
                        if (!previous.isEmpty() && series.displayName.endsWith(previous))
                            series.displayName.chop(previous.size());
                        if (!next.isEmpty() && !series.displayName.endsWith(" · " + next))
                            series.displayName += " · " + next;
                        src.module = next;
                    } else if (series.displayName == file + " · " + series.channel) {
                        series.displayName = file + " · " + name;
                    }
                } else if (!src.detectorGroup.isEmpty() && series.displayName.endsWith(" " + src.quantity)) {
                    series.displayName.chop(src.quantity.size());
                    series.displayName += quantity;
                }
                series.source->quantity = quantity;
                series.source->contentSha256 = fingerprint(files_.value(series.dataKey()), name);
            }
            series.channel = name;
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
    bind(energyShift_, "energyShift", &SpectrumSeries::energyShiftEv);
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
    status->setSizeGripEnabled(!embedded_);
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
        auto *shortcut = new QShortcut(key, embedded_ && key != QKeySequence("Ctrl+I") ? pages_->widget(1) : this);
        connect(shortcut, &QShortcut::activated, this, task);
    };
    if (embedded_)
        bind(QKeySequence("Ctrl+I"), [this] { chooseFiles(false); });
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
    bind(QKeySequence(Qt::Key_F), [this] { if (autoScale_->isVisible()) autoScale_->toggle(); });
    bind(QKeySequence(Qt::Key_L), [this] { if (log_->isVisible()) log_->toggle(); });
    bind(QKeySequence(Qt::Key_G), [this] { if (grid_->isVisible()) grid_->toggle(); });
    bind(QKeySequence::Find, [this] {
        if (browserPanel_->isVisible()) {
            seriesFilter_->setFocus();
            seriesFilter_->selectAll();
        }
    });
    for (int i = 0; i < view_->count(); ++i)
        bind(QKeySequence(Qt::Key_1 + i), [this, i] { if (group() && view_->isVisible()) view_->setCurrentIndex(i); });
}
} // namespace compare
