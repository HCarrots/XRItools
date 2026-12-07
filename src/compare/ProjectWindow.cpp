#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QUndoStack>
#include <QtConcurrentRun>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <QProcess>
#else
#include <QDesktopServices>
#endif

using namespace compare::ui;

namespace compare {
namespace {
class Change final : public QUndoCommand {
public:
    using Task = std::function<void()>;
    Change(Task undo, Task redo, QString key)
        : undo_(std::move(undo)), redo_(std::move(redo)), key_(std::move(key)) { clock_.start(); }

    int id() const override { return key_.isEmpty() ? -1 : 1; }

    bool mergeWith(const QUndoCommand *other) override {
        const auto *next = static_cast<const Change *>(other);
        if (key_ != next->key_ || clock_.elapsed() > 500)
            return false;
        redo_ = next->redo_;
        clock_.restart();
        return true;
    }

    void undo() override { undo_(); }

    void redo() override {
        if (first_)
            first_ = false;
        else
            redo_();
    }

private:
    Task undo_, redo_;
    QString key_;
    QElapsedTimer clock_;
    bool first_ = true;
};

struct Imported {
    QString requested, canonical;
    SpectrumFile data;
};

QString pathKey(const QString &path) {
#ifdef Q_OS_WIN
    return path.toCaseFolded();
#else
    return path;
#endif
}

QString itemId(const QListWidgetItem *item) {
    return item ? item->data(Qt::UserRole).toString() : QString{};
}

QString rangeText(Range range) {
    return ProjectWindow::tr("%1 – %2 eV").arg(range.low, 0, 'g', 10).arg(range.high, 0, 'g', 10);
}

QString axisText(const std::optional<Range> &range) {
    return range ? QStringLiteral("%1, %2").arg(range->low, 0, 'g', 12).arg(range->high, 0, 'g', 12) : QString{};
}

qsizetype warningsIn(const QVector<PreparedSeries> &curves) {
    return std::count_if(curves.cbegin(), curves.cend(), [](const PreparedSeries &curve) {
        return !curve.style.available || !curve.warnings.isEmpty() || !curve.error.isEmpty();
    });
}

class Thumbnail final : public QWidget {
public:
    Thumbnail(const EnergyGroup &entry, QVector<PreparedSeries> curves, QWidget *parent, std::function<void()> open)
        : QWidget(parent), chart_(this), open_(std::move(open)) {
        chart_.hide();
        chart_.setData(entry, std::move(curves));
        caption_ = ProjectWindow::tr("%1 · %2 条 · %3").arg(entry.name).arg(entry.series.size()).arg(rangeText(entry.window));
        setAccessibleName(caption_);
        setToolTip(caption_);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMinimumSize(20, 20);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        const QRect title = rect().adjusted(4, 0, -4, 0);
        const int line = painter.fontMetrics().height() + 4;
        painter.drawText(title.x(), line - 5,
            painter.fontMetrics().elidedText(caption_, Qt::ElideRight, title.width()));
        if (height() > line) {
            const auto scale = std::min(width() / 480., (height() - line) / 336.);
            painter.translate((width() - 480 * scale) / 2, line);
            painter.scale(scale, scale);
            chart_.paintDisplay(painter, QSizeF(480, 336));
        }
        if (hasFocus()) {
            painter.resetTransform();
            painter.setPen(palette().highlight().color());
            painter.drawRect(rect().adjusted(0, 0, -1, -1));
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
            open_();
    }

    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Space)
            open_();
        else
            QWidget::keyPressEvent(event);
    }

private:
    RootCanvas chart_;
    std::function<void()> open_;
    QString caption_;
};

template<class Entries>
void moveItems(const QStringList &ids, const QString &target, bool after, Entries &entries) {
    Entries moving, remaining;
    if (ids.contains(target))
        return;
    for (const auto &entry : std::as_const(entries))
        (ids.contains(entry.id) ? moving : remaining).append(entry);
    auto position = std::find_if(remaining.begin(), remaining.end(), [&target](const auto &entry) { return entry.id == target; });
    if (after && position != remaining.end())
        ++position;
    const auto index = position - remaining.begin();
    entries = remaining.mid(0, index) + moving + remaining.mid(index);
}
}

EnergyGroup *ProjectWindow::findGroup(const QString &id) {
    if (project_)
        for (auto &entry : project_->groups)
            if (entry.id == id)
                return &entry;
    return nullptr;
}

EnergyGroup *ProjectWindow::group() {
    return project_ ? findGroup(project_->activeGroup) : nullptr;
}

ProjectWindow::GroupSession &ProjectWindow::session() {
    return sessions_[project_->activeGroup];
}

QStringList ProjectWindow::selected() const {
    return project_ ? sessions_.value(project_->activeGroup).selected : QStringList{};
}

QStringList ProjectWindow::selectedGroups() const {
    QStringList ids;
    for (const auto *item : groups_->selectedItems())
        ids.append(itemId(item));
    return ids;
}

void ProjectWindow::updateRecent() {
    auto paths = settings_.value("compare/recentProjects").toStringList();
    paths.removeIf([](const QString &entry) { return !QFileInfo(entry).isFile(); });
    paths.removeDuplicates();
    if (paths.size() > 8)
        paths.resize(8);
    settings_.setValue("compare/recentProjects", paths);
    for (auto *menu : {recentMenu_, recentStartup_}) {
        menu->clear();
        for (const auto &path : paths) {
            const auto draft = QFileInfo(path).absolutePath().endsWith("/compare-drafts");
            QString name = QFileInfo(path).fileName();
            if (draft) {
                CompareProject stored;
                QString error;
                if (CompareProject::load(path, stored, error))
                    name = stored.name;
            }
            auto *action = menu->addAction(name);
            action->setToolTip(path);
            connect(action, &QAction::triggered, this, [this, path] { openProject(path); });
        }
        if (paths.isEmpty())
            menu->addAction(tr("没有最近项目"))->setEnabled(false);
    }
}

void ProjectWindow::startProject() {
    if (!finishPending())
        return;
    auto draft = CompareProject::create(tr("未命名项目"));
    if (!overview_)
        draft.groups.front().comparison.mode = ComparisonMode(viewMode_);
    resetProject(std::move(draft), {});
    changed();
    groupName_->setFocus();
}

void ProjectWindow::chooseProject() {
    if (busy_)
        return;
    const auto path = QFileDialog::getOpenFileName(this, tr("打开项目"), QFileInfo(path_).absolutePath(),
                                                  tr("XRICompare 项目 (*.compare.json)"));
    if (!path.isEmpty())
        openProject(path);
}

bool ProjectWindow::openProject(const QString &path) {
    if (!finishPending())
        return false;
    CompareProject loaded;
    QString error;
    if (!CompareProject::load(path, loaded, error)) {
        feedback(tr("打开项目失败：%1").arg(error), true);
        return false;
    }
    resetProject(std::move(loaded), QFileInfo(path).absoluteFilePath());
    auto paths = settings_.value("compare/recentProjects").toStringList();
    paths.removeAll(path_);
    paths.prepend(path_);
    settings_.setValue("compare/recentProjects", paths);
    updateRecent();
    QStringList sources;
    for (const auto &entry : std::as_const(project_->groups))
        for (const auto &series : entry.series)
            if (!series.source)
                sources.append(series.sourcePath);
    addFiles(sources, true);
    return true;
}

void ProjectWindow::resetProject(CompareProject project, const QString &path) {
    closeImport();
    project_ = std::move(project);
    path_ = path;
    dirty_ = false;
    saveError_.clear();
    retryPath_.clear();
    issues_.clear();
    sessions_.clear();
    groupWarnings_.clear();
    files_ = project_->sourceCache;
    undo_->clear();
    autosave_->stop();
    pages_->setCurrentIndex(1);
    feedback({});
    if (auto *active = group(); active && !overview_)
        viewMode_ = int(active->comparison.mode);
    refresh();
    applyPanelLayout();
    title();
}

void ProjectWindow::showEvent(QShowEvent *event) {
    QMainWindow::showEvent(event);
    if (project_)
        applyPanelLayout();
}

void ProjectWindow::applyPanelLayout() {
    leftPanel_->setHidden(leftCollapsed_);
    rightPanel_->setHidden(rightCollapsed_);
    const int left = leftCollapsed_ ? 0 : leftWidth_, right = rightCollapsed_ ? 0 : rightWidth_;
    splitter_->setSizes({left, std::max(370, splitter_->width() - left - right), right});
}

bool ProjectWindow::finishPending() {
    if (busy_) {
        feedback(tr("操作仍在进行。"));
        return false;
    }
    return !dirty_ || save();
}

bool ProjectWindow::save(bool asNew) {
    if (!project_)
        return false;
    const auto previous = path_;
    QString destination = retryPath_.isEmpty() ? previous : retryPath_;
    if (asNew) {
        QFileDialog picker(this, tr("另存为"), previous.isEmpty() ? QDir::homePath() : QFileInfo(previous).absolutePath(),
                           tr("XRICompare 项目 (*.compare.json)"));
        picker.setAcceptMode(QFileDialog::AcceptSave);
        picker.setFileMode(QFileDialog::AnyFile);
        picker.setDefaultSuffix("compare.json");
        picker.selectFile(project_->name + ".compare.json");
        if (picker.exec() != QDialog::Accepted)
            return false;
        destination = picker.selectedFiles().front();
    } else if (destination.isEmpty()) {
        const QDir drafts(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/compare-drafts");
        QDir().mkpath(drafts.absolutePath());
        destination = drafts.filePath(newId() + ".compare.json");
    }
    QString error;
    autosave_->stop();
    if (!project_->save(destination, error)) {
        saveError_ = tr("保存失败：%1").arg(error);
        retryPath_ = destination;
        feedback(saveError_, true);
        retry_->show();
        dirty_ = true;
        title();
        return false;
    }
    path_ = QFileInfo(destination).absoluteFilePath();
    dirty_ = false;
    if (!saveError_.isEmpty())
        feedback({});
    saveError_.clear();
    retryPath_.clear();
    retry_->hide();
    auto recent = settings_.value("compare/recentProjects").toStringList();
    const bool newPath = path_ != previous || !recent.contains(path_);
    if (asNew && QFileInfo(previous).absolutePath().endsWith("/compare-drafts") && previous != path_) {
        // Keep the recovery file on disk and show the published copy in the recent list.
        recent.removeAll(previous);
    }
    if (newPath) {
        recent.removeAll(path_);
        recent.prepend(path_);
        settings_.setValue("compare/recentProjects", recent);
        updateRecent();
    }
    title();
    return true;
}

void ProjectWindow::changed(bool immediate) {
    dirty_ = true;
    title();
    autosave_->start(immediate ? 0 : 500);
}

void ProjectWindow::title() {
    setWindowTitle(project_ ? tr("%1[*] — XRICompare").arg(project_->name) : QStringLiteral("XRICompare"));
    setWindowModified(dirty_);
    projectName_->setText(project_ ? project_->name : QString{});
    projectName_->setToolTip(projectName_->text());
    UiTheme::setTone(savedState_, dirty_ ? UiTheme::Tone::Warning : UiTheme::Tone::Ready);
    savedState_->setText(dirty_ ? tr("未保存") : tr("已保存"));
}

void ProjectWindow::closeEvent(QCloseEvent *event) {
    closing_ = finishPending();
    if (closing_)
        storeLayout();
    event->setAccepted(closing_);
}

bool ProjectWindow::restartForLanguage(const QString &language) {
    const bool quitOnClose = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const bool closed = close();
    QStringList arguments{"--language", language};
    if (!path_.isEmpty())
        arguments << "--project" << path_;
    const bool result = closed && relaunch_ && relaunch_(arguments);
    QApplication::setQuitOnLastWindowClosed(quitOnClose);
    if (closed && !result) {
        closing_ = false;
        show();
        feedback(tr("无法重新启动 XRICompare。"), true);
    }
    return result;
}

void ProjectWindow::showProjectSettings() {
    if (!project_ || busy_)
        return;
    auto *popup = new QWidget(this, Qt::Popup);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    auto *form = new QFormLayout(popup);
    auto *name = named(new QLineEdit(project_->name, popup), "ProjectName");
    form->addRow(tr("项目名称"), name);
    connect(name, &QLineEdit::editingFinished, popup, [this, name] {
        const auto value = name->text().trimmed();
        if (!project_ || value.isEmpty() || value == project_->name)
            return;
        auto before = snapshot();
        project_->name = value;
        commit(std::move(before), "projectName");
    });
    connect(name, &QLineEdit::returnPressed, popup, &QWidget::close);
    popup->move(projectButton_->mapToGlobal(QPoint(0, projectButton_->height())));
    popup->show();
    name->selectAll();
    name->setFocus();
}

void ProjectWindow::togglePanel(bool left) {
    auto *panel = left ? leftPanel_ : rightPanel_;
    auto &collapsed = left ? leftCollapsed_ : rightCollapsed_;
    auto &preferred = left ? leftWidth_ : rightWidth_;
    auto sizes = splitter_->sizes();
    const int index = left ? 0 : 2;
    if (!collapsed && sizes[index] > 0)
        preferred = sizes[index];
    collapsed = !collapsed;
    panel->setHidden(collapsed);
    sizes[index] = collapsed ? 0 : preferred;
    sizes[1] = std::max(370, splitter_->width() - sizes[0] - sizes[2] - 2 * splitter_->handleWidth());
    splitter_->setSizes(sizes);
    storeLayout();
}

void ProjectWindow::storeLayout() {
    const auto sizes = splitter_->sizes();
    if (sizes[0] > 0)
        leftWidth_ = sizes[0];
    if (sizes[2] > 0)
        rightWidth_ = sizes[2];
    settings_.setValue("compare/layout/geometry", saveGeometry());
    settings_.setValue("compare/layout/leftWidth", leftWidth_);
    settings_.setValue("compare/layout/rightWidth", rightWidth_);
    settings_.setValue("compare/layout/leftCollapsed", leftCollapsed_);
    settings_.setValue("compare/layout/rightCollapsed", rightCollapsed_);
    settings_.setValue("compare/layout/view", viewMode_);
    settings_.sync();
}

ProjectWindow::Snapshot ProjectWindow::snapshot() const {
    return {*project_, sessions_};
}

void ProjectWindow::commit(Snapshot before, const QString &merge) {
    const auto after = snapshot();
    undo_->push(new Change([this, before] { restore(before); }, [this, after] { restore(after); }, merge));
    changed();
    refresh();
}

void ProjectWindow::restore(Snapshot state) {
    const auto active = project_->activeGroup;
    const auto currentViews = sessions_;
    project_ = std::move(state.project);
    sessions_ = std::move(state.groups);
    groupWarnings_.clear();
    for (auto it = currentViews.cbegin(); it != currentViews.cend(); ++it)
        if (findGroup(it.key()))
            sessions_[it.key()].view = it->view;
    if (findGroup(active))
        project_->activeGroup = active;
    if (group() && !overview_)
        viewMode_ = int(group()->comparison.mode);
    refresh();
    changed(true);
}

void ProjectWindow::updateGroup(const QString &field, const std::function<void(EnergyGroup &)> &change) {
    if (updating_ || !group())
        return;
    auto before = snapshot();
    const auto id = project_->activeGroup;
    change(*group());
    commit(std::move(before), id + '/' + field);
}

void ProjectWindow::updateSeries(const QString &field, const std::function<void(SpectrumSeries &, int)> &change) {
    const auto ids = selected();
    if (updating_ || ids.isEmpty() || !group())
        return;
    auto before = snapshot();
    for (auto &entry : group()->series) {
        const auto index = ids.indexOf(entry.id);
        if (index >= 0)
            change(entry, int(index));
    }
    commit(std::move(before), project_->activeGroup + '/' + ids.join('/') + '/' + field);
}

void ProjectWindow::addGroup() {
    if (!project_ || busy_)
        return;
    auto before = snapshot();
    auto &entry = project_->addGroup();
    if (!overview_)
        viewMode_ = int(entry.comparison.mode);
    commit(std::move(before));
    groupName_->setFocus();
    groupName_->selectAll();
}

void ProjectWindow::deleteGroups() {
    auto ids = selectedGroups();
    if (!project_ || busy_)
        return;
    if (ids.isEmpty() && group())
        ids.append(group()->id);
    if (ids.isEmpty() || QMessageBox::question(this, tr("删除能区组"),
        tr("删除选中的 %1 个能区组？").arg(ids.size()), QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    auto before = snapshot();
    project_->groups.removeIf([&ids](const EnergyGroup &entry) { return ids.contains(entry.id); });
    for (const auto &id : ids)
        sessions_.remove(id);
    if (project_->groups.isEmpty())
        project_->activeGroup.clear();
    else if (!group())
        project_->activeGroup = project_->groups.front().id;
    if (group() && !overview_)
        viewMode_ = int(group()->comparison.mode);
    commit(std::move(before));
}

void ProjectWindow::removeSeries() {
    const auto ids = selected();
    if (ids.isEmpty() || !group() || busy_ || QMessageBox::question(this, tr("移除系列"),
        tr("移除选中的 %1 条谱？").arg(ids.size()), QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    auto before = snapshot();
    auto *active = group();
    active->series.removeIf([&ids](const SpectrumSeries &entry) { return ids.contains(entry.id); });
    if (ids.contains(active->comparison.reference))
        active->comparison.reference.clear();
    session().selected.clear();
    session().anchor.clear();
    commit(std::move(before));
}

void ProjectWindow::copySeries(const QString &destination) {
    if (!group() || selected().isEmpty() || busy_)
        return;
    if (destination.isEmpty()) {
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (const auto &entry : std::as_const(project_->groups)) {
            if (entry.id == project_->activeGroup)
                continue;
            connect(menu->addAction(entry.name), &QAction::triggered, this, [this, id = entry.id] { copySeries(id); });
        }
        if (menu->isEmpty()) {
            menu->deleteLater();
            feedback(tr("先添加另一个能区组。"));
        } else {
            menu->popup(seriesBar_->mapToGlobal(QPoint(0, seriesBar_->height())));
        }
        return;
    }
    auto before = snapshot();
    auto *target = findGroup(destination);
    if (!target)
        return;
    const auto ids = selected();
    int duplicates = 0;
    int added = 0;
    for (const auto &entry : std::as_const(group()->series)) {
        if (!ids.contains(entry.id))
            continue;
        if (std::any_of(target->series.cbegin(), target->series.cend(), [&entry](const SpectrumSeries &other) {
            return pathKey(other.sourcePath) == pathKey(entry.sourcePath) && other.channel == entry.channel;
        })) {
            ++duplicates;
            continue;
        }
        auto copy = entry;
        copy.id = newId();
        target->series.append(std::move(copy));
        ++added;
    }
    if (added) {
        resolveWindow(*target);
        groupWarnings_.remove(destination);
        commit(std::move(before));
    }
    if (duplicates)
        feedback(tr("已跳过 %1 条重复谱。").arg(duplicates));
}

void ProjectWindow::reorder(bool groups, const QStringList &ids, const QString &target, bool after) {
    if (!group() || ids.isEmpty() || ids.contains(target))
        return;
    auto before = snapshot();
    if (groups)
        moveItems(ids, target, after, project_->groups);
    else
        moveItems(ids, target, after, group()->series);
    commit(std::move(before));
}

void ProjectWindow::enterGroup(const QString &id, bool fromOverview) {
    if (!findGroup(id))
        return;
    if (id == project_->activeGroup && !fromOverview)
        return;
    project_->activeGroup = id;
    if (fromOverview) {
        overview_ = false;
        const QSignalBlocker blocker(groups_);
        for (int i = 0; i < groups_->count(); ++i)
            if (itemId(groups_->item(i)) == id) {
                groups_->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
                break;
            }
    }
    if (!overview_)
        viewMode_ = int(group()->comparison.mode);
    refresh();
    changed();
}

void ProjectWindow::selectSeries(const QString &id, Qt::KeyboardModifiers modifiers) {
    if (!group())
        return;
    auto &state = session();
    if (!id.isEmpty() && modifiers.testFlag(Qt::ShiftModifier) && !state.anchor.isEmpty()) {
        const auto &entries = std::as_const(group()->series);
        const auto row = [&entries](const QString &key) {
            return std::find_if(entries.cbegin(), entries.cend(), [&key](const auto &entry) { return entry.id == key; }) - entries.cbegin();
        };
        const auto a = row(state.anchor), b = row(id);
        state.selected.clear();
        if (a < entries.size() && b < entries.size())
            for (auto i = a;; i += a <= b ? 1 : -1) {
                state.selected.append(entries[i].id);
                if (i == b)
                    break;
            }
    } else if (!id.isEmpty() && modifiers.testFlag(Qt::ControlModifier)) {
        if (!state.selected.removeOne(id))
            state.selected.append(id);
        state.anchor = id;
    } else {
        state.selected = id.isEmpty() ? QStringList{} : QStringList{id};
        state.anchor = id;
    }
    {
        const QScopedValueRollback<bool> guard(updating_, true);
        for (int i = 0; i < seriesBar_->count(); ++i) {
            auto *item = seriesBar_->item(i);
            if (itemId(item) == id)
                seriesBar_->setCurrentItem(item, QItemSelectionModel::NoUpdate);
            item->setSelected(state.selected.contains(itemId(item)));
        }
    }
    selectionChanged();
}

void ProjectWindow::selectionChanged() {
    const auto ids = selected();
    canvas_->setSelection(ids);
    for (int row = 0; row < seriesBar_->count(); ++row) {
        auto *item = seriesBar_->item(row);
        if (const auto *chip = seriesBar_->itemWidget(item)) {
            auto *caption = chip->findChild<QLabel *>("SeriesChipLabel");
            auto colors = seriesBar_->palette();
            if (ids.contains(itemId(item)))
                colors.setBrush(QPalette::WindowText, colors.highlightedText());
            caption->setPalette(colors);
        }
    }
    controls();
}

void ProjectWindow::groupContext(QPoint point) {
    auto *item = groups_->itemAt(point);
    if (!item)
        return;
    if (!item->isSelected())
        groups_->setCurrentItem(item);
    const auto ids = selectedGroups();
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (ids.size() == 1) {
        connect(menu->addAction(tr("重命名")), &QAction::triggered, this, [this] {
            if (rightPanel_->isHidden())
                togglePanel(false);
            selectSeries({}, Qt::NoModifier);
            groupName_->setFocus();
            groupName_->selectAll();
        });
    }
    connect(menu->addAction(tr("删除能区组")), &QAction::triggered, this, &ProjectWindow::deleteGroups);
    menu->popup(groups_->viewport()->mapToGlobal(point));
}

void ProjectWindow::seriesContext(QPoint point) {
    const auto id = itemId(seriesBar_->itemAt(point));
    if (id.isEmpty())
        return;
    if (!selected().contains(id))
        selectSeries(id, Qt::NoModifier);
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (selected().size() == 1) {
        connect(menu->addAction(tr("重命名")), &QAction::triggered, this, [this] {
            if (rightPanel_->isHidden())
                togglePanel(false);
            seriesName_->setFocus();
            seriesName_->selectAll();
        });
    }
    connect(menu->addAction(tr("移除")), &QAction::triggered, this, &ProjectWindow::removeSeries);
    auto *destinations = menu->addMenu(tr("复制到其他能区组"));
    for (const auto &entry : std::as_const(project_->groups))
        if (entry.id != project_->activeGroup)
            connect(destinations->addAction(entry.name), &QAction::triggered, this, [this, id = entry.id] { copySeries(id); });
    destinations->setEnabled(!destinations->isEmpty());
    menu->popup(seriesBar_->viewport()->mapToGlobal(point));
}

void ProjectWindow::setViewMode(int index) {
    if (updating_ || !group() || index < 0 || index > 3)
        return;
    viewMode_ = index;
    overview_ = index == 3;
    settings_.setValue("compare/layout/view", viewMode_);
    if (!overview_ && group()->comparison.mode != ComparisonMode(index)) {
        QString reference = group()->comparison.reference;
        if (index == int(ComparisonMode::Ratio) && reference.isEmpty())
            for (const auto &curve : canvas_->curves())
                if (curve.error.isEmpty()) {
                    reference = curve.style.id;
                    break;
                }
        updateGroup("comparison", [index, reference](EnergyGroup &entry) {
            entry.comparison.mode = ComparisonMode(index);
            entry.comparison.reference = reference;
        });
    } else {
        refresh();
    }
}

void ProjectWindow::resetView() {
    if (!group())
        return;
    session().view.reset();
    canvas_->setView({});
    if (group()->plot.xRange || group()->plot.yRange) {
        updateGroup("axes", [](EnergyGroup &entry) {
            entry.plot.xRange.reset();
            entry.plot.yRange.reset();
        });
    } else {
        loadView();
    }
}

void ProjectWindow::updateAxis(bool x) {
    if (updating_ || !group())
        return;
    auto *editor = x ? xRange_ : yRange_;
    const auto value = editor->text().trimmed();
    auto &range = x ? group()->plot.xRange : group()->plot.yRange;
    if (value.isEmpty() && !range)
        return;
    std::optional<Range> requested;
    if (!value.isEmpty()) {
        const auto ends = value.split(',');
        bool lowOk = false, highOk = false;
        const Range parsed{ends.value(0).toDouble(&lowOk), ends.value(1).toDouble(&highOk)};
        if (ends.size() != 2 || !lowOk || !highOk || !parsed.valid() || (!x && group()->plot.logY && parsed.low <= 0)) {
            editor->setText(axisText(range));
            feedback(tr("量程需输入有效的下限和上限；对数 Y 下限须大于零。"), true);
            return;
        }
        if (range && range->low == parsed.low && range->high == parsed.high)
            return;
        requested = parsed;
    }
    session().view.reset();
    updateGroup("axes", [x, requested](EnergyGroup &entry) { (x ? entry.plot.xRange : entry.plot.yRange) = requested; });
}

Range ProjectWindow::bandRange(RootCanvas::Band band) const {
    const auto &entries = project_->groups;
    for (const auto &entry : entries)
        if (entry.id == project_->activeGroup)
            return band == RootCanvas::Window ? entry.window
                : band == RootCanvas::PreEdge ? entry.normalization.edge : entry.normalization.baseline;
    return {};
}

void ProjectWindow::setBand(EnergyGroup &entry, RootCanvas::Band band, Range value) const {
    if (band == RootCanvas::Window) {
        entry.window = value;
        entry.autoWindow = false;
    } else if (band == RootCanvas::PreEdge) {
        entry.normalization.edge = value;
    } else {
        entry.normalization.baseline = value;
    }
}

void ProjectWindow::setBandValue(RootCanvas::Band band, Range value, bool merge) {
    if (!group() || !value.valid())
        return;
    const auto previous = bandRange(band);
    if (value.low == previous.low && value.high == previous.high)
        return;
    auto before = snapshot();
    setBand(*group(), band, value);
    commit(std::move(before), merge ? group()->id + "/band/" + QString::number(band) : QString{});
}

void ProjectWindow::moveBand(RootCanvas::Band band, double step) {
    if (!group())
        return;
    const auto value = bandRange(band);
    setBandValue(band, {value.low + step, value.high + step}, true);
}

void ProjectWindow::editBand(RootCanvas::Band band, QPoint position) {
    if (!group())
        return;
    auto *popup = named(new QWidget(this, Qt::Popup), "BandPopover");
    popup->setAttribute(Qt::WA_DeleteOnClose);
    auto *layout = new QFormLayout(popup);
    auto *low = number(popup, "BandLow");
    auto *high = number(popup, "BandHigh");
    for (auto *field : {low, high})
        field->setSingleStep(.2);
    const auto value = bandRange(band);
    low->setValue(value.low);
    high->setValue(value.high);
    layout->addRow(tr("下限 (eV)"), low);
    layout->addRow(tr("上限 (eV)"), high);
    connect(low, &QDoubleSpinBox::valueChanged, popup, [this, band, high](double v) {
        setBandValue(band, {v, high->value()}, true);
    });
    connect(high, &QDoubleSpinBox::valueChanged, popup, [this, band, low](double v) {
        setBandValue(band, {low->value(), v}, true);
    });
    popup->adjustSize();
    const auto bounds = screen()->availableGeometry();
    popup->move(std::clamp(position.x(), bounds.left(), std::max(bounds.left(), bounds.right() - popup->width())),
                std::clamp(position.y(), bounds.top(), std::max(bounds.top(), bounds.bottom() - popup->height())));
    popup->installEventFilter(this);
    popup->show();
    low->setFocus();
    low->selectAll();
}

bool ProjectWindow::eventFilter(QObject *watched, QEvent *event) {
    const auto type = event->type();
    if (type == QEvent::DragEnter || type == QEvent::DragMove || type == QEvent::Drop) {
        auto *widget = qobject_cast<QWidget *>(watched);
        if (widget && widget != this && widget->window() == this) {
            auto *drag = static_cast<QDropEvent *>(event);
            if (drag->mimeData()->hasUrls()) {
                if (busy_)
                    drag->ignore();
                else if (type == QEvent::Drop)
                    dropEvent(drag);
                else
                    drag->acceptProposedAction();
                return true;
            }
        }
    }
    if (watched == seriesBar_ && event->type() == QEvent::Resize)
        QTimer::singleShot(0, this, &ProjectWindow::sizeSeriesBar);
    if (event->type() == QEvent::MouseButtonDblClick && splitter_) {
        for (int i = 1; i <= 2; ++i)
            if (watched == splitter_->handle(i)) {
                togglePanel(i == 1);
                return true;
            }
    }
    if (event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        for (int i = 0; i < 3; ++i)
            if (watched == bandLabels_[i] && (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down)) {
                moveBand(RootCanvas::Band(i), (key->key() == Qt::Key_Up ? 1 : -1) *
                         (key->modifiers().testFlag(Qt::ShiftModifier) ? 2. : .2));
                return true;
            }
        if (watched == seriesBar_ && key->key() == Qt::Key_Space) {
            selectSeries(itemId(seriesBar_->currentItem()), key->modifiers());
            return true;
        }
        if (watched->objectName() == "BandPopover" && key->key() == Qt::Key_Escape) {
            static_cast<QWidget *>(watched)->close();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void ProjectWindow::feedback(const QString &message, bool error) {
    if (!saveError_.isEmpty() && message != saveError_) {
        feedback_->setToolTip(saveError_ + '\n' + message);
        return;
    }
    UiTheme::setStatus(feedback_, message, error ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
    feedback_->setToolTip(message);
}

void ProjectWindow::working(bool active, const QString &message) {
    busy_ = active;
    addGroupButton_->setEnabled(project_ && !busy_);
    addButton_->setEnabled(project_ && !busy_);
    exportButton_->setEnabled(group() && !busy_);
    settingsAction_->setEnabled(project_ && !busy_);
    if (active) {
        progress_->setRange(0, 0);
        busyDelay_->start();
    } else {
        busyDelay_->stop();
        progress_->hide();
    }
    if (!message.isEmpty())
        feedback(message);
}

void ProjectWindow::chooseFiles(bool folder) {
    if (!project_ || busy_)
        return;
    const auto start = settings_.value("compare/lastDirectory").toString();
    QStringList paths;
    if (folder) {
        const auto path = QFileDialog::getExistingDirectory(this, tr("从文件夹添加谱"), start);
        if (!path.isEmpty())
            paths.append(path);
    } else {
        paths = QFileDialog::getOpenFileNames(this, tr("添加谱"), start, tr("所有文件 (*)"));
    }
    if (paths.isEmpty())
        return;
    if (!group())
        addGroup();
    addFiles(paths);
}

void ProjectWindow::dragEnterEvent(QDragEnterEvent *event) {
    const auto urls = event->mimeData()->urls();
    if (!busy_ && std::any_of(urls.cbegin(), urls.cend(),
            [](const QUrl &url) { return url.isLocalFile(); }))
        event->acceptProposedAction();
}

void ProjectWindow::dropEvent(QDropEvent *event) {
    if (busy_)
        return;
    QStringList paths;
    for (const auto &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    if (paths.isEmpty())
        return;
    if (!project_)
        startProject();
    if (!group())
        addGroup();
    if (group()) {
        addFiles(paths);
        event->acceptProposedAction();
    }
}

void ProjectWindow::addFiles(const QStringList &paths, bool opening) {
    if (paths.isEmpty() || busy_ || !project_)
        return;
    if (!opening) {
        const QFileInfo first(paths.first());
        settings_.setValue("compare/lastDirectory", first.isDir() ? first.absoluteFilePath() : first.absolutePath());
        scanImport(paths);
        return;
    }
    working(true, tr("正在读取谱线…"));
    auto *watcher = new QFutureWatcher<QVector<Imported>>(this);
    connect(watcher, &QFutureWatcher<QVector<Imported>>::finished, this, [this, watcher] {
        const auto results = watcher->result();
        int failed = 0;
        for (const auto &item : results) {
            files_.insert(item.requested, item.data);
            if (item.data.error.isEmpty())
                continue;
            ++failed;
            for (const auto &entry : std::as_const(project_->groups))
                for (const auto &series : entry.series)
                    if (!series.source && series.sourcePath == item.requested)
                        issues_.append({entry.id, series.id, item.requested, item.data.error});
        }
        for (auto &entry : project_->groups)
            resolveWindow(entry);
        groupWarnings_.clear();
        working(false);
        feedback(failed ? tr("%1 个源文件无法读取。").arg(failed) : QString{}, failed > 0);
        refresh();
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([paths] {
        auto sources = paths;
        sources.removeDuplicates();
        QVector<Imported> records;
        for (const auto &path : std::as_const(sources))
            records.append({path, QFileInfo(path).canonicalFilePath(), SpectrumFile::read(path)});
        return records;
    }));
}

std::optional<Range> ProjectWindow::groupExtent(const EnergyGroup &entry) const {
    std::optional<Range> extent;
    for (const auto &series : entry.series) {
        const auto file = files_.constFind(series.dataKey());
        if (file == files_.cend() || !file->error.isEmpty() || file->energy.isEmpty() || !file->channels.contains(series.channel))
            return {};
        const Range span{file->energy.front(), file->energy.back()};
        extent = extent ? Range{std::max(extent->low, span.low), std::min(extent->high, span.high)} : span;
    }
    return extent;
}

bool ProjectWindow::resolveWindow(EnergyGroup &entry) {
    for (auto &series : entry.series)
        series.available = series.source ? files_.contains(series.dataKey()) : QFileInfo(series.sourcePath).isFile();
    if (!entry.autoWindow)
        return false;
    const auto extent = groupExtent(entry);
    if (!extent || !extent->valid() || (extent->low == entry.window.low && extent->high == entry.window.high))
        return false;
    entry.window = *extent;
    return true;
}

void ProjectWindow::showProblems() {
    problems_->clear();
    for (qsizetype i = 0; i < issues_.size(); ++i) {
        const auto &problem = issues_[i];
        auto *item = new QListWidgetItem(tr("%1：%2").arg(QFileInfo(problem.path).fileName(), problem.reason), problems_);
        item->setData(Qt::UserRole, i);
        item->setToolTip(problem.path + '\n' + problem.reason);
    }
    auto *popup = problems_->window();
    popup->move(problemLink_->mapToGlobal(QPoint(problemLink_->width() - popup->width(), -popup->height())));
    popup->show();
    problems_->setFocus();
}

void ProjectWindow::locate(const Issue &issue) {
    if (!findGroup(issue.group))
        return;
    enterGroup(issue.group, overview_);
    if (!issue.series.isEmpty()) {
        selectSeries(issue.series, Qt::NoModifier);
        seriesBar_->setFocus();
        seriesBar_->scrollToItem(seriesBar_->currentItem());
    } else {
        groups_->setFocus();
        groups_->scrollToItem(groups_->currentItem());
    }
    feedback(tr("%1：%2").arg(issue.path, issue.reason), true);
}

void ProjectWindow::rebuildGroups() {
    if (!project_)
        return;
    const auto selected = selectedGroups();
    bool sameOrder = groups_->count() == project_->groups.size();
    for (int i = 0; sameOrder && i < groups_->count(); ++i)
        sameOrder = itemId(groups_->item(i)) == std::as_const(project_->groups)[i].id;
    if (!sameOrder)
        groups_->clear();
    for (int i = 0; i < project_->groups.size(); ++i) {
        const auto &entry = std::as_const(project_->groups)[i];
        auto *item = sameOrder ? groups_->item(i) : new QListWidgetItem(groups_);
        item->setData(Qt::UserRole, entry.id);
        const auto count = std::count_if(issues_.begin(), issues_.end(), [&entry](const Issue &issue) {
            return issue.group == entry.id;
        });
        if (!groupWarnings_.contains(entry.id) && !busy_)
            groupWarnings_.insert(entry.id, warningsIn(prepare(entry, files_)));
        const auto warnings = std::max<qsizetype>(count, groupWarnings_.value(entry.id));
        item->setText(warnings ? tr("%1  ·  %2  ·  ⚠ %3").arg(entry.name).arg(entry.series.size()).arg(warnings)
                               : tr("%1  ·  %2").arg(entry.name).arg(entry.series.size()));
        item->setToolTip(tr("%1 · %2 条 · %3").arg(entry.name).arg(entry.series.size()).arg(rangeText(entry.window)));
        item->setSizeHint(QSize(110, 32));
        if (entry.id == project_->activeGroup)
            groups_->setCurrentItem(item, QItemSelectionModel::NoUpdate);
        if (!sameOrder)
            item->setSelected(selected.contains(entry.id) || entry.id == project_->activeGroup);
    }
}

void ProjectWindow::rebuildSeries() {
    const auto ids = selected();
    seriesBar_->clear();
    for (const auto &curve : canvas_->curves()) {
        const auto &entry = curve.style;
        auto *item = new QListWidgetItem(seriesBar_);
        item->setData(Qt::UserRole, entry.id);
        auto notes = curve.warnings;
        if (!curve.error.isEmpty())
            notes.prepend(curve.error);
        const bool warning = !notes.isEmpty();
        item->setToolTip((QStringList{entry.displayName, entry.sourcePath} + notes).join('\n'));
        item->setData(Qt::AccessibleTextRole, entry.displayName + (warning ? tr("，有问题") : QString{}));
        item->setSizeHint(QSize(std::clamp(seriesBar_->fontMetrics().horizontalAdvance(entry.displayName) + 53, 96, 188), 30));
        auto *chip = named(new QWidget(seriesBar_), "SeriesChip");
        auto *layout = new QHBoxLayout(chip);
        layout->setContentsMargins(5, 0, 5, 0);
        chip->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *color = new QLabel(chip);
        QPixmap swatch(12, 12);
        swatch.fill(QColor(entry.colorKey));
        color->setPixmap(swatch);
        layout->addWidget(color);
        auto *caption = named(new QLabel(chip), "SeriesChipLabel");
        caption->setTextFormat(Qt::PlainText);
        caption->setText(chip->fontMetrics().elidedText(entry.displayName, Qt::ElideRight, item->sizeHint().width() - 52));
        caption->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        caption->setEnabled(entry.visible);
        layout->addWidget(caption, 1);
        if (warning) {
            auto *badge = new QLabel(chip);
            UiTheme::setTone(badge, curve.error.isEmpty() ? UiTheme::Tone::Warning : UiTheme::Tone::Error);
            badge->setText(QStringLiteral("⚠"));
            layout->addWidget(badge);
        }
        seriesBar_->setItemWidget(item, chip);
        item->setSelected(ids.contains(entry.id));
        if (item->isSelected()) {
            auto colors = seriesBar_->palette();
            colors.setBrush(QPalette::WindowText, colors.highlightedText());
            caption->setPalette(colors);
        }
        if (!ids.isEmpty() && entry.id == ids.last())
            seriesBar_->setCurrentItem(item, QItemSelectionModel::NoUpdate);
    }
    sizeSeriesBar();
}

void ProjectWindow::sizeSeriesBar() {
    int total = 0;
    for (int i = 0; i < seriesBar_->count(); ++i)
        total += seriesBar_->item(i)->sizeHint().width();
    const int height = total > std::max(seriesBar_->width() - 4, 1) ? 64 : 32;
    if (seriesBar_->minimumHeight() != height)
        seriesBar_->setFixedHeight(height);
}

void ProjectWindow::rebuildOverview() {
    auto *grid = static_cast<QGridLayout *>(overviewGrid_->layout());
    while (auto *item = grid->takeAt(0)) {
        if (auto *tile = item->widget()) {
            tile->hide();
            tile->deleteLater();
        }
        delete item;
    }
    for (int row = 0; row < grid->rowCount(); ++row)
        grid->setRowStretch(row, 0);
    if (!project_)
        return;
    const int total = int(project_->groups.size());
    for (int i = 0; i < total; ++i) {
        const auto &entry = std::as_const(project_->groups)[i];
        auto *tile = named(new Thumbnail(entry, prepare(entry, files_), overviewGrid_,
            [this, id = entry.id] { enterGroup(id, true); }), "OverviewTile");
        grid->addWidget(tile, i / 2, i % 2);
        tile->show();
        grid->setRowStretch(i / 2, 1);
    }
    for (int column = 0; column < 2; ++column)
        grid->setColumnStretch(column, 1);
    grid->activate();
}

void ProjectWindow::draw() {
    auto *active = group();
    if (!active) {
        canvas_->setData({}, {});
        canvas_->setEditing(false);
        emptyPlot_->setVisible(project_.has_value());
        return;
    }
    resolveWindow(*active);
    canvas_->setView(session().view);
    canvas_->setData(*active, prepare(*active, files_));
    if (!busy_)
        groupWarnings_.insert(active->id, warningsIn(canvas_->curves()));
    canvas_->setEditing(!active->series.isEmpty());
    canvas_->setSelection(selected());
    emptyPlot_->setVisible(active->series.isEmpty());
}

void ProjectWindow::refresh() {
    const QScopedValueRollback<bool> guard(updating_, true);
    draw();
    rebuildGroups();
    rebuildSeries();
    controls();
    loadView();
    if (overview_)
        rebuildOverview();
    refreshImportTargets();
}

void ProjectWindow::loadView() {
    const QScopedValueRollback<bool> guard(updating_, true);
    const auto *active = group();
    view_->setEnabled(active);
    views_->setCurrentIndex(overview_ && active ? 1 : 0);
    seriesBar_->setVisible(active && !overview_);
    view_->setCurrentIndex(overview_ ? 3 : viewMode_);
    step_->setVisible(active && !overview_ && active->comparison.mode == ComparisonMode::Waterfall);
    reference_->setVisible(active && !overview_ && active->comparison.mode == ComparisonMode::Ratio);
    for (auto *widget : {autoScale_, log_, grid_})
        widget->setVisible(active && !overview_);
    findChild<QToolButton *>("ResetView")->setVisible(active && !overview_);
    if (!active)
        return;
    autoScale_->setChecked(!session().view && !active->plot.xRange && !active->plot.yRange);
    log_->setChecked(active->plot.logY);
    grid_->setChecked(active->plot.grid);
}

void ProjectWindow::controls() {
    const QScopedValueRollback<bool> guard(updating_, true);
    const auto *active = group();
    addGroupButton_->setEnabled(project_ && !busy_);
    addButton_->setEnabled(project_ && !busy_);
    exportButton_->setEnabled(active && !busy_);
    settingsAction_->setEnabled(project_ && !busy_);
    inspector_->setEnabled(active && !overview_);
    problemLink_->setVisible(!issues_.isEmpty());
    problemLink_->setText(QStringLiteral("<a href=\"activate\"><img src=\":/assets/lucide/circle-alert.svg\" width=\"14\" height=\"14\"> %1</a>")
        .arg(tr("问题 (%1)").arg(issues_.size()).toHtmlEscaped()));
    if (!active) {
        summary_->clear();
        selectedArea_->clear();
        return;
    }

    groupName_->setText(active->name);
    for (int i = 0; i < 3; ++i)
        bandLabels_[i]->setText(rangeText(bandRange(RootCanvas::Band(i))));
    mode_->setCurrentIndex(int(active->normalization.mode));
    const bool areaMode = active->normalization.mode == NormalizationMode::Area;
    percent_->setVisible(areaMode && !mode_->parentWidget()->property("expandedSettings").toBool());
    percent_->setChecked(active->normalization.percent);
    groupArea_->setVisible(areaMode);
    groupArea_->setText(tr("A = —"));
    QVector<SourceSnapshot> groupSources;
    for (const auto &entry : active->series)
        if (entry.source)
            groupSources.append(*entry.source);
    QStringList groupNotes;
    if (const auto extent = groupExtent(*active))
        groupNotes.append(extent->valid() ? tr("组内交集 %1").arg(rangeText(*extent)) : tr("组内能区不相交"));
    if (mixedI0(groupSources))
        groupNotes.append(i0Warning());
    groupImportWarning_->setText(groupNotes.join('\n'));
    groupImportWarning_->setVisible(!groupNotes.isEmpty());
    automaticWindow_->setChecked(active->autoWindow);
    baseline_->setChecked(active->normalization.baselineEnabled);
    const auto overrides = std::count_if(active->series.cbegin(), active->series.cend(),
        [](const SpectrumSeries &entry) { return entry.normalizationOverride.has_value(); });
    overrideCount_->setVisible(overrides > 0);
    overrideCount_->setText(tr("%1 条谱保留旧项目中的归一化覆盖。").arg(overrides));
    xRange_->setText(axisText(active->plot.xRange));
    yRange_->setText(axisText(active->plot.yRange));
    invert_->setChecked(active->plot.invertX);
    const int figure = active->widthMm == 86.36 ? 0 : active->widthMm == 177.8 ? 1 : 2;
    figureWidth_->setCurrentIndex(figure);
    customWidth_->setVisible(figure == 2);
    customWidth_->setValue(active->widthMm);
    step_->setValue(active->comparison.offset);
    reference_->clear();
    reference_->addItem(tr("参考谱"), QString{});
    for (const auto &entry : active->series)
        reference_->addItem(entry.displayName, entry.id);
    reference_->setCurrentIndex(std::max(0, reference_->findData(active->comparison.reference)));

    const auto ids = selected();
    const PreparedSeries *first = nullptr;
    qsizetype missing = 0, uncovered = 0;
    bool hasArea = false;
    for (const auto &curve : canvas_->curves()) {
        if (curve.style.id == ids.value(0))
            first = &curve;
        missing += !curve.style.available;
        uncovered += !curve.energy.isEmpty() && curve.normalized.coverage < 1.0 - 1e-12;
        if (!hasArea && std::isfinite(curve.normalized.area)) {
            hasArea = true;
            groupArea_->setText(tr("A = %1").arg(curve.normalized.area, 0, 'g', 5));
        }
    }
    missing += std::count_if(issues_.cbegin(), issues_.cend(), [active](const Issue &entry) {
        return entry.group == active->id && entry.series.isEmpty() && !QFileInfo::exists(entry.path);
    });
    summary_->setText(tr("%1 条 · %2 缺失 · %3 未覆盖").arg(active->series.size()).arg(missing).arg(uncovered));
    summary_->setProperty("missing", missing);
    summary_->setProperty("uncovered", uncovered);
    selectedArea_->setText(first && ids.size() == 1 && std::isfinite(first->normalized.area)
        ? tr("A(选中) = %1").arg(first->normalized.area, 0, 'g', 5) : QString{});
    inspector_->setCurrentIndex(first ? 1 : 0);
    if (!first)
        return;
    const auto &entry = first->style;
    const bool single = ids.size() == 1;
    seriesName_->setEnabled(single);
    seriesName_->setText(single ? entry.displayName : tr("已选 %1 条").arg(ids.size()));
    channel_->clear();
    const auto found = files_.constFind(entry.dataKey());
    if (found != files_.cend())
        for (const auto &column : found->channels)
            if (!entry.source || entry.source->detectorGroup.isEmpty() || groupFor(column) == entry.source->detectorGroup)
                channel_->addItem(column);
    if (channel_->findText(entry.channel) < 0)
        channel_->addItem(entry.channel);
    channel_->setCurrentText(entry.channel);
    channel_->setEnabled(single && channel_->count() > 1);
    {
        const QString swatch = QStringLiteral("<span style=\"color:%1\">■</span> ").arg(QColor(entry.colorKey).name());
        color_->setText(QStringLiteral("<a href=\"activate\">%1%2</a>").arg(single ? swatch : QString{}, tr("选择颜色").toHtmlEscaped()));
    }
    marker_->setCurrentIndex(std::max(0, marker_->findData(entry.marker)));
    width_->setValue(entry.lineWidth);
    scale_->setValue(entry.scale);
    offset_->setValue(entry.offset);
    const auto visibility = std::count_if(canvas_->curves().cbegin(), canvas_->curves().cend(), [&ids](const PreparedSeries &curve) {
        return ids.contains(curve.style.id) && curve.style.visible;
    });
    visible_->setTristate(visibility > 0 && visibility < ids.size());
    visible_->setCheckState(visibility == ids.size() ? Qt::Checked : visibility == 0 ? Qt::Unchecked : Qt::PartiallyChecked);
    source_->setVisible(single);
    reloadSource_->setVisible(single);
    source_->setProperty("path", entry.sourcePath);
    labelLink(source_, QFileInfo(entry.sourcePath).fileName());
    source_->setToolTip(entry.sourcePath);
    coverage_->setVisible(single);
    coverage_->setText(tr("覆盖率 %1%").arg(first->normalized.coverage * 100, 0, 'f', 1));
    seriesArea_->setVisible(single && std::isfinite(first->normalized.area));
    seriesArea_->setText(tr("A = %1").arg(first->normalized.area, 0, 'g', 5));
    seriesError_->setVisible(single);
    auto notes = first->warnings;
    if (!first->error.isEmpty())
        notes.prepend(first->error);
    seriesError_->setText(notes.join('\n'));
}
} // namespace compare
