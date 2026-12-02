#include "ProjectWindow.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <algorithm>

namespace compare {
namespace {
enum GroupOperation { Rename, Copy, Remove, Up, Down };

QDoubleSpinBox *number(QWidget *parent, double min = -1e50, double max = 1e50, int decimals = 10) {
    auto *field = new QDoubleSpinBox(parent);
    field->setDecimals(decimals);
    field->setRange(min, max);
    field->setKeyboardTracking(false);
    field->setSingleStep(.1);
    field->setMinimumWidth(76);
    field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    return field;
}

QComboBox *modes(QWidget *parent) {
    auto *combo = new QComboBox(parent);
    combo->addItems({ProjectWindow::tr("无"), ProjectWindow::tr("面积"), ProjectWindow::tr("峰值"), ProjectWindow::tr("前边均值")});
    return combo;
}

QWidget *row(QWidget *parent, std::initializer_list<QWidget *> widgets) {
    auto *container = new QWidget(parent);
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    for (auto *widget : widgets)
        layout->addWidget(widget);
    return container;
}

QFormLayout *column(QGridLayout *layout, int index) {
    auto *form = new QFormLayout;
    layout->addLayout(form, 0, index);
    layout->setColumnStretch(index, 1);
    return form;
}

QString pathKey(const QString &path) {
#ifdef Q_OS_WIN
    return path.toCaseFolded();
#else
    return path;
#endif
}

void findSpectra(const QFileInfo &entry, int depth, QStringList &paths) {
    if (entry.isFile()) {
        const auto path = entry.canonicalFilePath();
        if (!path.isEmpty() && !paths.contains(path) && SpectrumFile::hasHeader(path))
            paths.append(path);
    } else if (entry.isDir() && depth >= 0) {
        const auto children = QDir(entry.absoluteFilePath()).entryInfoList(
            QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
        for (const auto &child : children)
            findSpectra(child, depth - 1, paths);
    }
}

QString seriesText(const SpectrumSeries &entry) {
    return QStringLiteral("%1  [%2]").arg(entry.displayName, entry.channel);
}
} // namespace

QWidget *ProjectWindow::RangeFields::create(QWidget *parent, const QString &id) {
    low = number(parent);
    high = number(parent);
    if (!id.isEmpty()) {
        low->setObjectName(id + "Low");
        high->setObjectName(id + "High");
    }
    return row(parent, {low, new QLabel("–", parent), high});
}

void ProjectWindow::RangeFields::set(Range value) const {
    low->setValue(value.low);
    high->setValue(value.high);
}

Range ProjectWindow::RangeFields::get() const {
    return {low->value(), high->value()};
}

void ProjectWindow::NormFields::add(QFormLayout *form, QWidget *parent) {
    mode = modes(parent);
    percent = new QCheckBox(tr("百分比"), parent);
    baseline = new QCheckBox(tr("扣基线"), parent);
    form->addRow(tr("归一化"), row(parent, {mode, percent}));
    form->addRow(tr("前边区 (eV)"), edge.create(parent));
    form->addRow(baseline, background.create(parent));
    const auto enable = [fields = *this] {
        fields.percent->setEnabled(fields.mode->currentIndex() == int(NormalizationMode::Area));
        const bool edgeStep = fields.mode->currentIndex() == int(NormalizationMode::EdgeStep);
        fields.edge.low->setEnabled(edgeStep);
        fields.edge.high->setEnabled(edgeStep);
        fields.background.low->setEnabled(fields.baseline->isChecked());
        fields.background.high->setEnabled(fields.baseline->isChecked());
    };
    QObject::connect(mode, &QComboBox::currentIndexChanged, parent, enable);
    QObject::connect(baseline, &QCheckBox::toggled, parent, enable);
    enable();
}

void ProjectWindow::NormFields::set(const Normalization &settings) const {
    mode->setCurrentIndex(int(settings.mode));
    percent->setChecked(settings.percent);
    edge.set(settings.edge);
    baseline->setChecked(settings.baselineEnabled);
    background.set(settings.baseline);
}

Normalization ProjectWindow::NormFields::get() const {
    return {NormalizationMode(mode->currentIndex()), percent->isChecked(), edge.get(),
            baseline->isChecked(), background.get()};
}

ProjectWindow::ProjectWindow(QWidget *parent, Relaunch relaunch, const QString &language)
    : QMainWindow(parent), settings_("XRItools", "XRICompare"),
      relaunch_(std::move(relaunch)), language_(language) {
    resize(1150, 750);
    setAcceptDrops(true);
    autosave_ = new QTimer(this);
    autosave_->setInterval(800);
    autosave_->setSingleShot(true);
    connect(autosave_, &QTimer::timeout, this, [this] { save(); });
    setupMenus();
    pages_ = new QStackedWidget(this);
    pages_->addWidget(startup());
    pages_->addWidget(editor());
    setCentralWidget(pages_);
    recent();
    loadControls();
    title();
}

void ProjectWindow::setupMenus() {
    auto *file = menuBar()->addMenu(tr("项目"));
    groupMenu_ = menuBar()->addMenu(tr("能区组"));
    seriesMenu_ = menuBar()->addMenu(tr("系列"));
    auto *exports = menuBar()->addMenu(tr("导出"));
    auto *languageMenu = menuBar()->addMenu(tr("语言(&L)"));
    languageMenu->setObjectName("LanguageMenu");
    auto *choices = new QActionGroup(languageMenu);
    const auto addLanguage = [&](const QString &label, const QString &code) {
        auto *action = languageMenu->addAction(label);
        action->setObjectName("Language_" + code);
        action->setCheckable(true);
        action->setChecked(code == language_);
        action->setData(code);
        choices->addAction(action);
    };
    addLanguage(QStringLiteral("简体中文"), "zh_CN");
    addLanguage(QStringLiteral("English"), "en");
    connect(choices, &QActionGroup::triggered, this, [this, choices](const QAction *action) {
        const auto language = action->data().toString();
        if (language != language_ && !restartForLanguage(language)) {
            for (auto *option : choices->actions())
                option->setChecked(option->data().toString() == language_);
        }
    });
    auto *toolbar = addToolBar(tr("项目"));
    toolbar->setMovable(false);
    const auto add = [this](QMenu *menu, const QString &name, auto task,
                            const QKeySequence &shortcut = {}, bool inProject = true) {
        auto *action = menu->addAction(name);
        action->setShortcut(shortcut);
        connect(action, &QAction::triggered, this, task);
        if (inProject)
            projectActions_.append(action);
        return action;
    };
    add(file, tr("新建项目"), [this] { startProject(); }, QKeySequence::New, false);
    toolbar->addAction(add(file, tr("打开项目"), [this] { chooseProject(); }, QKeySequence::Open, false));
    toolbar->addAction(add(file, tr("保存"), [this] { save(); }, QKeySequence::Save));
    add(file, tr("另存为"), [this] { save(true); }, QKeySequence::SaveAs);
    add(file, tr("项目默认值"), [this] { editDefaults(); });
    add(file, tr("关闭项目"), [this] {
        if (!allowClose())
            return;
        autosave_->stop();
        project_.reset();
        dirty_ = false;
        files_.clear();
        path_.clear();
        refresh();
        recent();
        pages_->setCurrentIndex(0);
        title();
    }, QKeySequence::Close);
    toolbar->addSeparator();
    toolbar->addAction(add(groupMenu_, tr("新建组"), [this] {
        project_->addGroup();
        modified();
        refresh();
    }));
    add(groupMenu_, tr("重命名组"), [this] { editGroup(Rename); });
    add(groupMenu_, tr("复制组"), [this] { editGroup(Copy); });
    delete_ = add(groupMenu_, tr("删除组"), [this] { editGroup(Remove); });
    up_ = add(groupMenu_, tr("上移组"), [this] { editGroup(Up); });
    down_ = add(groupMenu_, tr("下移组"), [this] { editGroup(Down); });
    toolbar->addAction(add(seriesMenu_, tr("添加谱"), [this] {
        addFiles(QFileDialog::getOpenFileNames(this, tr("添加谱"), settings_.value("compare/lastDirectory").toString(),
                                             tr("所有文件 (*)")));
    }));
    copy_ = add(seriesMenu_, tr("复制到另一组"), [this] { copySeries(); });
    remove_ = add(seriesMenu_, tr("移除系列"), [this] {
        auto *active = group();
        if (active->comparison.reference == selection_)
            active->comparison.reference.clear();
        active->series.removeIf([this](const SpectrumSeries &entry) { return entry.id == selection_; });
        modified();
        refresh();
    });
    toolbar->addSeparator();
    toolbar->addAction(add(exports, tr("导出当前组"), [this] { exportCurrent(false); }));
    add(exports, tr("导出全部组"), [this] { exportCurrent(true); });
}

bool ProjectWindow::restartForLanguage(const QString &language) {
    const bool savePending = autosave_->isActive();
    autosave_->stop();
    const bool quitOnClose = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const bool closed = close();
    QStringList arguments{"--language", language};
    if (!path_.isEmpty())
        arguments << "--project" << path_;
    const bool relaunched = closed && relaunch_ && relaunch_(arguments);
    QApplication::setQuitOnLastWindowClosed(quitOnClose);
    if (relaunched)
        return true;
    if (savePending && dirty_)
        autosave_->start();
    if (closed) {
        show();
        QMessageBox::critical(this, tr("语言切换失败"), tr("无法重新启动 XRICompare。"));
    }
    return false;
}

QWidget *ProjectWindow::startup() {
    auto *page = new QWidget(this);
    auto *outer = new QVBoxLayout(page);
    auto *center = new QWidget(page);
    center->setMinimumWidth(370);
    center->setMaximumWidth(520);
    auto *layout = new QVBoxLayout(center);
    auto *heading = new QLabel("XRICompare", center);
    auto font = heading->font();
    font.setPointSize(24);
    font.setBold(true);
    heading->setFont(font);
    layout->addWidget(heading);
    auto *create = new QPushButton(tr("新建项目"), center);
    auto *open = new QPushButton(tr("打开项目"), center);
    layout->addWidget(row(center, {create, open}));
    layout->addSpacing(12);
    layout->addWidget(new QLabel(tr("最近项目"), center));
    recent_ = new QListWidget(center);
    recent_->setMaximumHeight(208);
    layout->addWidget(recent_);
    outer->addStretch();
    outer->addWidget(center, 0, Qt::AlignHCenter);
    outer->addStretch();
    connect(create, &QPushButton::clicked, this, [this] { startProject(); });
    connect(open, &QPushButton::clicked, this, [this] { chooseProject(); });
    connect(recent_, &QListWidget::itemActivated, this, [this](const QListWidgetItem *item) {
        openProject(item->data(Qt::UserRole).toString());
    });
    return page;
}

QWidget *ProjectWindow::editor() {
    auto *split = new QSplitter(Qt::Horizontal, this);
    split->setChildrenCollapsible(false);
    tree_ = new QTreeWidget(split);
    tree_->setObjectName("compareProjectTree");
    tree_->setHeaderHidden(true);
    tree_->setMinimumWidth(200);
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *right = new QSplitter(Qt::Vertical, split);
    right->setChildrenCollapsible(false);
    canvas_ = new RootCanvas(right);
    panels_ = new QTabWidget(right);
    panels_->addTab(groupPanel(), tr("能区组"));
    panels_->addTab(seriesPanel(), tr("系列"));
    split->setStretchFactor(1, 1);
    split->setSizes({235, 915});
    right->setStretchFactor(0, 1);
    right->setSizes({520, 188});
    connect(tree_, &QTreeWidget::currentItemChanged, this, [this](const QTreeWidgetItem *item) {
        if (!project_ || !item)
            return;
        const auto id = item->data(0, Qt::UserRole).toString();
        selection_ = item->data(0, Qt::UserRole + 1).toString();
        if (!id.isEmpty() && project_->activeGroup != id) {
            project_->activeGroup = id;
            modified();
        }
        draw();
        loadControls();
        panels_->setCurrentIndex(selection_.isEmpty() ? 0 : 1);
    });
    connect(tree_, &QTreeWidget::customContextMenuRequested, this, [this](QPoint point) {
        if (auto *item = tree_->itemAt(point)) {
            tree_->setCurrentItem(item);
            auto *menu = selection_.isEmpty() ? groupMenu_ : seriesMenu_;
            menu->exec(tree_->viewport()->mapToGlobal(point));
        }
    });
    return split;
}

QWidget *ProjectWindow::groupPanel() {
    auto *page = new QWidget(this);
    auto *layout = new QGridLayout(page);
    auto *norm = column(layout, 0);
    auto *comparison = column(layout, 1);
    auto *axes = column(layout, 2);
    autoWindow_ = new QCheckBox(tr("自动"), page);
    autoWindow_->setObjectName("compareAutoWindow");
    autoWindow_->setToolTip(tr("取组内谱线的最低和最高能量。"));
    norm->addRow(tr("窗口 (eV)"), row(page, {window_.create(page, "compareWindow"), autoWindow_}));
    norm_.add(norm, page);
    norm_.mode->setObjectName("compareNormalization");

    comparison_ = new QComboBox(page);
    comparison_->addItems({tr("叠加"), tr("瀑布"), tr("比值")});
    reference_ = new QComboBox(page);
    reference_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    reference_->setMinimumContentsLength(8);
    step_ = number(page);
    reverse_ = new QCheckBox(tr("反转顺序"), page);
    comparison->addRow(tr("比较"), comparison_);
    comparison->addRow(tr("间距"), row(page, {step_, reverse_}));
    comparison->addRow(tr("参考谱"), reference_);

    manualX_ = new QCheckBox(tr("限定 X"), page);
    manualY_ = new QCheckBox(tr("限定 Y"), page);
    log_ = new QCheckBox(tr("对数 Y"), page);
    grid_ = new QCheckBox(tr("网格"), page);
    invert_ = new QCheckBox(tr("反转 X"), page);
    axes->addRow(manualX_, xRange_.create(page));
    axes->addRow(manualY_, yRange_.create(page));
    axes->addRow(row(page, {log_, grid_, invert_}));
    status_ = new QLabel(page);
    status_->setObjectName("compareGroupStatus");
    layout->addWidget(status_, 1, 0, 1, 3);
    layout->setRowStretch(2, 1);

    const auto apply = [this] { applyGroup(); };
    for (auto *combo : {norm_.mode, comparison_, reference_})
        connect(combo, &QComboBox::currentIndexChanged, this, apply);
    for (auto *check : {autoWindow_, norm_.percent, norm_.baseline, reverse_, manualX_, manualY_, log_, grid_, invert_})
        connect(check, &QCheckBox::toggled, this, apply);
    for (const auto &range : {window_, norm_.edge, norm_.background, xRange_, yRange_})
        for (auto *field : {range.low, range.high})
            connect(field, &QDoubleSpinBox::editingFinished, this, apply);
    connect(step_, &QDoubleSpinBox::editingFinished, this, apply);
    return page;
}

QWidget *ProjectWindow::seriesPanel() {
    auto *page = new QWidget(this);
    auto *layout = new QGridLayout(page);
    auto *identity = column(layout, 0);
    auto *style = column(layout, 1);
    auto *values = column(layout, 2);
    label_ = new QLineEdit(page);
    channel_ = new QComboBox(page);
    visible_ = new QCheckBox(tr("显示"), page);
    override_ = new QPushButton(tr("归一化设置"), page);
    identity->addRow(tr("名称"), label_);
    identity->addRow(tr("通道"), channel_);
    identity->addRow(row(page, {visible_, override_}));

    color_ = new QPushButton(tr("颜色"), page);
    marker_ = new QComboBox(page);
    marker_->addItem(tr("无"), "none");
    marker_->addItem(tr("圆"), "circle");
    marker_->addItem(tr("方"), "square");
    marker_->addItem(tr("三角"), "triangle");
    width_ = number(page, .1, 20, 1);
    style->addRow(color_);
    style->addRow(tr("标记"), marker_);
    style->addRow(tr("线宽"), width_);

    scale_ = number(page);
    offset_ = number(page);
    values->addRow(tr("倍率"), scale_);
    values->addRow(tr("偏移"), offset_);
    info_ = new QLabel(page);
    info_->setWordWrap(true);
    info_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(info_, 1, 0, 1, 3);
    layout->setRowStretch(2, 1);
    const auto apply = [this] { applySeries(); };
    connect(label_, &QLineEdit::editingFinished, this, apply);
    connect(channel_, &QComboBox::currentIndexChanged, this, apply);
    connect(marker_, &QComboBox::currentIndexChanged, this, apply);
    connect(visible_, &QCheckBox::toggled, this, apply);
    for (auto *field : {scale_, offset_, width_})
        connect(field, &QDoubleSpinBox::editingFinished, this, apply);
    connect(override_, &QPushButton::clicked, this, [this] { editOverride(); });
    connect(color_, &QPushButton::clicked, this, [this] {
        auto *entry = series();
        const auto color = QColorDialog::getColor(QColor(entry->colorKey), this, tr("系列颜色"));
        if (color.isValid() && color.name() != entry->colorKey) {
            entry->colorKey = color.name();
            modified();
            draw();
            loadControls();
        }
    });
    return page;
}

void ProjectWindow::recent() {
    auto paths = settings_.value("compare/recentProjects").toStringList();
    paths.removeIf([](const QString &p) { return !QFileInfo(p).isFile(); });
    if (paths.size() > 8)
        paths.resize(8);
    settings_.setValue("compare/recentProjects", paths);
    recent_->clear();
    for (const auto &path : paths) {
        auto *item = new QListWidgetItem(QFileInfo(path).fileName(), recent_);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
    }
}

void ProjectWindow::remember() {
    auto paths = settings_.value("compare/recentProjects").toStringList();
    paths.removeIf([this](const QString &path) { return pathKey(path) == pathKey(path_); });
    paths.prepend(path_);
    settings_.setValue("compare/recentProjects", paths);
    recent();
}

void ProjectWindow::startProject() {
    if (!allowClose())
        return;
    bool accepted = false;
    const auto name = QInputDialog::getText(this, tr("新建项目"), tr("项目名称"), QLineEdit::Normal,
                                           tr("多谱比较"), &accepted).trimmed();
    if (!accepted || name.isEmpty())
        return;
    project_ = CompareProject::create(name);
    autosave_->stop();
    files_.clear();
    path_.clear();
    modified();
    refresh();
    pages_->setCurrentIndex(1);
}

void ProjectWindow::chooseProject() {
    const auto path = QFileDialog::getOpenFileName(this, tr("打开项目"), QFileInfo(path_).absolutePath(),
                                                   tr("XRICompare 项目 (*.compare.json)"));
    if (!path.isEmpty())
        openProject(path);
}
bool ProjectWindow::openProject(const QString &path) {
    if (!allowClose())
        return false;
    CompareProject loaded;
    QString error;
    if (!CompareProject::load(path, loaded, error)) {
        QMessageBox::critical(this, tr("打开项目失败"), error);
        return false;
    }
    project_ = std::move(loaded);
    files_.clear();
    path_ = QFileInfo(path).absoluteFilePath();
    dirty_ = false;
    autosave_->stop();
    remember();
    refresh();
    pages_->setCurrentIndex(1);
    title();
    return true;
}

bool ProjectWindow::allowClose() {
    if (!dirty_)
        return true;
    const auto answer = QMessageBox::question(this, tr("保存项目"), tr("保存对 %1 的修改？").arg(project_->name),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return save();
    return answer == QMessageBox::Discard;
}

bool ProjectWindow::save(bool asNew) {
    if (!project_)
        return false;
    autosave_->stop();
    QString destination = path_;
    if (asNew || destination.isEmpty()) {
        const auto suggestion = destination.isEmpty() ? project_->name + ".compare.json" : destination;
        destination = QFileDialog::getSaveFileName(this, tr("保存项目"), suggestion, tr("XRICompare 项目 (*.compare.json)"));
        if (destination.isEmpty())
            return false;
        if (!destination.endsWith(".compare.json", Qt::CaseInsensitive)) {
            destination += ".compare.json";
            if (QFileInfo::exists(destination) && QMessageBox::question(this, tr("确认覆盖"),
                tr("替换 %1？").arg(QFileInfo(destination).fileName()), QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Cancel) != QMessageBox::Yes)
                return false;
        }
    }
    QString error;
    if (!project_->save(destination, error)) {
        QMessageBox::critical(this, tr("保存项目失败"), error);
        return false;
    }
    path_ = QFileInfo(destination).absoluteFilePath();
    dirty_ = false;
    remember();
    title();
    return true;
}

void ProjectWindow::modified() {
    dirty_ = true;
    if (!path_.isEmpty())
        autosave_->start();
    title();
}

void ProjectWindow::title() {
    setWindowTitle(project_ ? QStringLiteral("%1[*] — XRICompare").arg(project_->name) : QStringLiteral("XRICompare"));
    setWindowModified(dirty_);
}

void ProjectWindow::closeEvent(QCloseEvent *event) {
    event->setAccepted(allowClose());
}

EnergyGroup *ProjectWindow::group() {
    if (project_)
        for (auto &entry : project_->groups)
            if (entry.id == project_->activeGroup)
                return &entry;
    return nullptr;
}

SpectrumSeries *ProjectWindow::series() {
    if (auto *active = group())
        for (auto &entry : active->series)
            if (entry.id == selection_)
                return &entry;
    return nullptr;
}

void ProjectWindow::refresh(const QString &selected) {
    const auto selectedId = selected;
    const QSignalBlocker blocker(tree_);
    tree_->clear();
    selection_ = selectedId;
    if (project_) {
        auto *root = new QTreeWidgetItem(tree_, {project_->name});
        root->setFlags(root->flags() & ~Qt::ItemIsSelectable);
        QTreeWidgetItem *current = nullptr;
        for (const auto &entry : project_->groups) {
            auto *item = new QTreeWidgetItem(root, {entry.name});
            item->setData(0, Qt::UserRole, entry.id);
            if (project_->activeGroup == entry.id)
                current = item;
            for (const auto &spectrum : entry.series) {
                auto *child = new QTreeWidgetItem(item, {seriesText(spectrum)});
                child->setData(0, Qt::UserRole, entry.id);
                child->setData(0, Qt::UserRole + 1, spectrum.id);
                child->setToolTip(0, spectrum.sourcePath);
                if (spectrum.id == selection_ && entry.id == project_->activeGroup)
                    current = child;
                if (!spectrum.available) {
                    child->setText(0, seriesText(spectrum) + tr(" · 缺失"));
                    child->setForeground(0, QColor("#656f79"));
                }
            }
        }
        tree_->expandAll();
        tree_->setCurrentItem(current);
    }
    draw();
    loadControls();
    panels_->setCurrentIndex(series() ? 1 : 0);
}

void ProjectWindow::loadControls() {
    const QScopedValueRollback<bool> guard(updating_, true);
    auto *active = group();
    auto *entry = series();
    for (auto *action : projectActions_)
        action->setEnabled(active);
    remove_->setEnabled(entry);
    copy_->setEnabled(entry && project_->groups.size() > 1);
    panels_->setTabEnabled(1, entry);
    if (!active)
        return;
    const auto index = active - project_->groups.data();
    up_->setEnabled(index > 0);
    down_->setEnabled(index + 1 < project_->groups.size());
    delete_->setEnabled(project_->groups.size() > 1);
    autoWindow_->setChecked(active->autoWindow);
    window_.set(active->window);
    window_.low->setEnabled(!active->autoWindow);
    window_.high->setEnabled(!active->autoWindow);
    norm_.set(active->normalization);
    comparison_->setCurrentIndex(int(active->comparison.mode));
    step_->setValue(active->comparison.offset);
    reverse_->setChecked(active->comparison.reverse);
    reference_->clear();
    reference_->addItem(tr("请选择"), QString{});
    for (const auto &candidate : active->series)
        reference_->addItem(seriesText(candidate), candidate.id);
    reference_->setCurrentIndex(std::max(0, reference_->findData(active->comparison.reference)));
    const bool waterfall = active->comparison.mode == ComparisonMode::Waterfall;
    step_->setEnabled(waterfall);
    reverse_->setEnabled(waterfall);
    reference_->setEnabled(active->comparison.mode == ComparisonMode::Ratio);
    manualX_->setChecked(active->plot.xRange.has_value());
    manualY_->setChecked(active->plot.yRange.has_value());
    xRange_.set(active->plot.xRange.value_or(active->window));
    yRange_.set(active->plot.yRange.value_or(Range{active->plot.logY ? .01 : 0, 1}));
    for (auto *field : {xRange_.low, xRange_.high})
        field->setEnabled(manualX_->isChecked());
    for (auto *field : {yRange_.low, yRange_.high})
        field->setEnabled(manualY_->isChecked());
    log_->setChecked(active->plot.logY);
    grid_->setChecked(active->plot.grid);
    invert_->setChecked(active->plot.invertX);
    if (!entry)
        return;
    label_->setText(entry->displayName);
    visible_->setChecked(entry->visible);
    scale_->setValue(entry->scale);
    offset_->setValue(entry->offset);
    width_->setValue(entry->lineWidth);
    marker_->setCurrentIndex(std::max(0, marker_->findData(entry->marker)));
    color_->setText(tr("颜色 %1").arg(entry->colorKey));
    override_->setText(entry->normalizationOverride ? tr("自定义归一化") : tr("继承组归一化"));
    channel_->clear();
    const auto file = files_.constFind(entry->sourcePath);
    if (file != files_.cend() && file->error.isEmpty())
        channel_->addItems(file->channels);
    if (channel_->findText(entry->channel) < 0)
        channel_->addItem(entry->channel);
    channel_->setCurrentText(entry->channel);
    channel_->setEnabled(channel_->count() > 1);
}

bool ProjectWindow::resolveWindow(EnergyGroup &group) {
    std::optional<Range> extent;
    for (auto &entry : group.series) {
        entry.available = QFileInfo(entry.sourcePath).isFile();
        if (entry.available && !files_.contains(entry.sourcePath))
            files_.insert(entry.sourcePath, SpectrumFile::read(entry.sourcePath));
        else if (!entry.available)
            files_.remove(entry.sourcePath);
        if (!group.autoWindow || !entry.available)
            continue;
        const auto file = files_.constFind(entry.sourcePath);
        if (!file->error.isEmpty() || file->energy.isEmpty() || !file->channels.contains(entry.channel))
            continue;
        const Range span{file->energy.first(), file->energy.last()};
        if (!extent)
            extent = span;
        else {
            extent->low = std::min(extent->low, span.low);
            extent->high = std::max(extent->high, span.high);
        }
    }
    if (!extent || !extent->valid() || (extent->low == group.window.low && extent->high == group.window.high))
        return false;
    group.window = *extent;
    return true;
}

void ProjectWindow::draw() {
    auto *active = group();
    if (!active) {
        canvas_->setData({}, {});
        return;
    }
    if (resolveWindow(*active))
        modified();
    auto curves = prepare(*active, files_);
    auto *root = tree_->topLevelItem(0);
    QTreeWidgetItem *groupItem = nullptr;
    for (int i = 0; root && i < root->childCount(); ++i)
        if (root->child(i)->data(0, Qt::UserRole).toString() == active->id) {
            groupItem = root->child(i);
            break;
        }
    int invalid = 0;
    int warnings = 0;
    for (qsizetype i = 0; i < curves.size(); ++i) {
        const auto &curve = curves[i];
        const auto &entry = curve.style;
        auto notes = curve.warnings;
        if (!curve.error.isEmpty())
            notes.prepend(curve.error);
        invalid += !curve.error.isEmpty();
        warnings += !curve.warnings.isEmpty();
        if (groupItem && i < groupItem->childCount()) {
            auto *item = groupItem->child(int(i));
            const auto label = seriesText(entry);
            item->setText(0, !entry.available ? label + tr(" · 缺失") : !curve.error.isEmpty() ? label + tr(" · 无效")
                            : !curve.warnings.isEmpty() ? label + tr(" · 警告") : label);
            const QColor color = !entry.available || !entry.visible ? QColor("#656f79")
                : !curve.error.isEmpty() ? QColor("#8c2330") : !curve.warnings.isEmpty() ? QColor("#674800") : QColor();
            item->setData(0, Qt::ForegroundRole, color.isValid() ? QVariant::fromValue(QBrush(color)) : QVariant{});
            item->setToolTip(0, (QStringList{entry.sourcePath} + notes).join('\n'));
            if (entry.available && !curve.error.isEmpty())
                item->setIcon(0, style()->standardIcon(QStyle::SP_MessageBoxCritical));
            else if (entry.available && !curve.warnings.isEmpty())
                item->setIcon(0, style()->standardIcon(QStyle::SP_MessageBoxWarning));
            else
                item->setIcon(0, {});
        }
        if (entry.id == selection_) {
            const auto file = files_.constFind(entry.sourcePath);
            if (file != files_.cend() && !file->energy.isEmpty()) {
                notes.prepend(tr("%1–%2 eV  ·  步长中位数 %3 eV  ·  通道 %4  ·  跳过 %5 行")
                    .arg(file->energy.first()).arg(file->energy.last()).arg(file->step)
                    .arg(file->channels.join(", ")).arg(file->skipped));
            }
            info_->setText(notes.join('\n'));
        }
    }
    QStringList status;
    if (invalid)
        status.append(tr("%1 条谱无效").arg(invalid));
    if (warnings)
        status.append(tr("%1 条谱有警告").arg(warnings));
    UiTheme::setStatus(status_, status.join("  ·  "),
        invalid ? UiTheme::Tone::Error : warnings ? UiTheme::Tone::Warning : UiTheme::Tone::Neutral);
    canvas_->setData(*active, std::move(curves));
}


void ProjectWindow::applyGroup() {
    if (updating_)
        return;
    auto *active = group();
    if (!active)
        return;
    const bool automatic = autoWindow_->isChecked();
    const auto window = automatic || active->autoWindow ? active->window : window_.get();
    const auto normalization = norm_.get();
    const PlotOptions plot{manualX_->isChecked() ? std::make_optional(xRange_.get()) : std::nullopt,
        manualY_->isChecked() ? std::make_optional(yRange_.get()) : std::nullopt,
        log_->isChecked(), grid_->isChecked(), invert_->isChecked()};
    if (!window.valid() || !normalization.edge.valid() || !normalization.baseline.valid() ||
        (plot.xRange && !plot.xRange->valid()) ||
        (plot.yRange && (!plot.yRange->valid() || (plot.logY && plot.yRange->low <= 0)))) {
        UiTheme::setStatus(status_, tr("上限须大于下限，对数 Y 的下限须大于零。"), UiTheme::Tone::Warning);
        return;
    }
    const Comparison comparison{ComparisonMode(comparison_->currentIndex()), step_->value(),
                               reference_->currentData().toString(), reverse_->isChecked()};
    const auto same = [](Range a, Range b) { return a.low == b.low && a.high == b.high; };
    const auto sameRange = [same](const auto &a, const auto &b) {
        return bool(a) == bool(b) && (!a || same(*a, *b));
    };
    const auto &old = active->normalization;
    const auto &c = active->comparison;
    const auto &p = active->plot;
    if (active->autoWindow == automatic && same(active->window, window) &&
        old.mode == normalization.mode && old.percent == normalization.percent &&
        same(old.edge, normalization.edge) && old.baselineEnabled == normalization.baselineEnabled &&
        same(old.baseline, normalization.baseline) &&
        c.mode == comparison.mode && c.offset == comparison.offset && c.reference == comparison.reference &&
        c.reverse == comparison.reverse && sameRange(p.xRange, plot.xRange) && sameRange(p.yRange, plot.yRange) &&
        p.logY == plot.logY && p.grid == plot.grid && p.invertX == plot.invertX)
        return;
    active->autoWindow = automatic;
    active->window = window;
    active->normalization = normalization;
    active->comparison = comparison;
    active->plot = plot;
    modified();
    draw();
    loadControls();
}

void ProjectWindow::applySeries() {
    if (updating_)
        return;
    auto *entry = series();
    if (!entry)
        return;
    const auto name = label_->text().trimmed();
    if (name.isEmpty()) {
        label_->setText(entry->displayName);
        return;
    }
    const auto channel = channel_->currentText();
    auto *active = group();
    if (channel != entry->channel) {
        const auto duplicate = std::find_if(active->series.begin(), active->series.end(), [&](const SpectrumSeries &other) {
            return other.id != entry->id && pathKey(other.sourcePath) == pathKey(entry->sourcePath) && other.channel == channel;
        });
        if (duplicate != active->series.end()) {
            if (QMessageBox::question(this, tr("替换系列"), tr("替换同一路径与通道的系列？"),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) {
                loadControls();
                return;
            }
            if (active->comparison.reference == duplicate->id)
                active->comparison.reference = entry->id;
            active->series.erase(duplicate);
            entry = series();
        }
    }
    const auto marker = marker_->currentData().toString();
    const bool visible = visible_->isChecked();
    const double scale = scale_->value();
    const double offset = offset_->value();
    const double width = width_->value();
    if (entry->displayName == name && entry->channel == channel && entry->marker == marker &&
        entry->visible == visible && entry->scale == scale && entry->offset == offset && entry->lineWidth == width)
        return;
    entry->displayName = name;
    entry->channel = channel;
    entry->marker = marker;
    entry->visible = visible;
    entry->scale = scale;
    entry->offset = offset;
    entry->lineWidth = width;
    modified();
    refresh(selection_);
}

void ProjectWindow::editDefaults() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("项目默认值"));
    auto *layout = new QFormLayout(&dialog);
    auto *mode = modes(&dialog);
    auto *width = number(&dialog, 30, 400, 2);
    RangeFields window;
    layout->addRow(tr("窗口 (eV)"), window.create(&dialog));
    layout->addRow(tr("归一化"), mode);
    layout->addRow(tr("图宽 (mm)"), width);
    window.set(project_->defaults.window);
    mode->setCurrentIndex(int(project_->defaults.normalization));
    width->setValue(project_->defaults.widthMm);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (window.get().valid())
            dialog.accept();
        else
            QMessageBox::warning(&dialog, tr("窗口无效"), tr("窗口上限须大于下限。"));
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        project_->defaults = {NormalizationMode(mode->currentIndex()), window.get(), width->value()};
        modified();
    }
}

void ProjectWindow::editOverride() {
    auto *entry = series();
    auto *active = group();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("系列归一化"));
    auto *layout = new QFormLayout(&dialog);
    auto *inherit = new QCheckBox(tr("继承能区组"), &dialog);
    inherit->setChecked(!entry->normalizationOverride);
    auto *form = new QWidget(&dialog);
    auto *inputs = new QFormLayout(form);
    inputs->setContentsMargins(0, 0, 0, 0);
    form->setEnabled(!inherit->isChecked());
    connect(inherit, &QCheckBox::toggled, form, &QWidget::setDisabled);
    layout->addRow(inherit);
    layout->addRow(form);
    RangeFields window;
    NormFields normalization;
    inputs->addRow(tr("窗口 (eV)"), window.create(form));
    normalization.add(inputs, form);
    const auto effective = entry->normalizationOverride.value_or(SeriesNormalization{active->window, active->normalization});
    window.set(effective.window);
    normalization.set(effective.settings);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (inherit->isChecked() || (window.get().valid() && normalization.edge.get().valid() &&
                                     normalization.background.get().valid()))
            dialog.accept();
        else
            QMessageBox::warning(&dialog, tr("区间无效"), tr("区间上限须大于下限。"));
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        entry->normalizationOverride = inherit->isChecked() ? std::nullopt :
            std::make_optional(SeriesNormalization{window.get(), normalization.get()});
        modified();
        loadControls();
        draw();
    }
}

void ProjectWindow::editGroup(int operation) {
    auto *active = group();
    auto &groups = project_->groups;
    const auto position = active - groups.data();
    QString selected = selection_;
    switch (operation) {
    case Rename: {
        bool accepted = false;
        const auto name = QInputDialog::getText(this, tr("重命名组"), tr("能区组名称"), QLineEdit::Normal,
                                               active->name, &accepted).trimmed();
        if (!accepted || name.isEmpty() || name == active->name)
            return;
        active->name = name;
        break;
    }
    case Copy: {
        auto copy = *active;
        copy.id = newId();
        copy.name += tr(" 副本");
        for (auto &entry : copy.series) {
            const auto id = newId();
            if (copy.comparison.reference == entry.id)
                copy.comparison.reference = id;
            entry.id = id;
        }
        project_->activeGroup = copy.id;
        groups.append(std::move(copy));
        selected.clear();
        break;
    }
    case Remove:
        if (QMessageBox::question(this, tr("删除组"), tr("删除能区组 %1？").arg(active->name),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
        groups.removeAt(position);
        project_->activeGroup = groups[std::min<qsizetype>(position, groups.size() - 1)].id;
        selected.clear();
        break;
    case Up:
    case Down:
        groups.move(position, position + (operation == Up ? -1 : 1));
        break;
    }
    modified();
    refresh(selected);
}

QString ProjectWindow::insertSeries(EnergyGroup &target, SpectrumSeries entry, bool reload) {
    const auto duplicate = std::find_if(target.series.begin(), target.series.end(), [&](const SpectrumSeries &other) {
        return pathKey(other.sourcePath) == pathKey(entry.sourcePath) && other.channel == entry.channel;
    });
    if (duplicate == target.series.end()) {
        entry.id = newId();
        target.series.append(std::move(entry));
        return target.series.last().id;
    }
    if (QMessageBox::question(this, tr("替换系列"),
        tr("替换同一路径与通道的 %1？").arg(seriesText(entry)),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return {};
    if (reload) {
        duplicate->sourcePath = entry.sourcePath;
        duplicate->available = entry.available;
    } else {
        entry.id = duplicate->id;
        *duplicate = std::move(entry);
    }
    return duplicate->id;
}

void ProjectWindow::addFiles(const QStringList &paths) {
    if (paths.isEmpty() || !group())
        return;
    auto *target = group();
    settings_.setValue("compare/lastDirectory", QFileInfo(paths.first()).absolutePath());
    QString selected;
    QStringList errors;
    for (const auto &path : paths) {
        const QFileInfo file(path);
        const auto source = file.canonicalFilePath();
        if (!file.isFile() || source.isEmpty()) {
            errors.append(path);
            continue;
        }
        auto spectrum = SpectrumFile::read(source);
        const auto name = SpectrumFile::displayName(source);
        if (!spectrum.error.isEmpty()) {
            errors.append(QStringLiteral("%1：%2").arg(name, spectrum.error));
            continue;
        }
        auto channel = spectrum.defaultChannel;
        if (channel.isEmpty()) {
            bool accepted = false;
            channel = QInputDialog::getItem(this, tr("选择通道"), tr("%1 缺少 Intensity，请选择通道。").arg(name),
                                           spectrum.channels, 0, false, &accepted);
            if (!accepted)
                continue;
        }
        SpectrumSeries entry;
        entry.sourcePath = source;
        entry.displayName = name;
        entry.channel = channel;
        entry.colorKey = RootStyle::color(target->series.size()).name();
        entry.available = true;
        const auto id = insertSeries(*target, std::move(entry), true);
        if (!id.isEmpty()) {
            files_.insert(source, std::move(spectrum));
            selected = id;
        }
    }
    if (!selected.isEmpty()) {
        modified();
        refresh(selected);
    }
    if (!errors.isEmpty())
        QMessageBox::warning(this, tr("部分谱无法添加"), errors.join('\n'));
}

void ProjectWindow::copySeries() {
    QStringList names;
    QVector<EnergyGroup *> destinations;
    for (auto &entry : project_->groups) {
        if (entry.id != project_->activeGroup) {
            names.append(QStringLiteral("%1. %2").arg(destinations.size() + 1).arg(entry.name));
            destinations.append(&entry);
        }
    }
    bool accepted = false;
    const auto name = QInputDialog::getItem(this, tr("复制系列"), tr("目标能区组"), names, 0, false, &accepted);
    if (!accepted)
        return;
    auto &target = *destinations[names.indexOf(name)];
    if (!insertSeries(target, *series(), false).isEmpty()) {
        resolveWindow(target);
        modified();
        refresh(selection_);
    }
}

void ProjectWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void ProjectWindow::dropEvent(QDropEvent *event) {
    const auto urls = event->mimeData()->urls();
    if (urls.size() == 1 && urls.first().isLocalFile() &&
        urls.first().toLocalFile().endsWith(".compare.json", Qt::CaseInsensitive)) {
        const auto path = urls.first().toLocalFile();
        if (QFileInfo(path).isFile() && !SpectrumFile::hasHeader(path)) {
            if (openProject(path))
                event->acceptProposedAction();
            return;
        }
    }
    QStringList paths;
    for (const auto &url : urls) {
        if (!url.isLocalFile())
            continue;
        const QFileInfo entry(url.toLocalFile());
        if (entry.isDir())
            findSpectra(entry, 2, paths);
        else if (entry.isFile())
            paths.append(entry.canonicalFilePath());
    }
    paths.removeDuplicates();
    if (paths.isEmpty()) {
        QMessageBox::warning(this, tr("未找到谱线"), tr("目录中没有带能量列表头的谱线文件。"));
        return;
    }
    if (!project_)
        startProject();
    if (project_) {
        addFiles(paths);
        event->acceptProposedAction();
    }
}
} // namespace compare
