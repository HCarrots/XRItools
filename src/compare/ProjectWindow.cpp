#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QButtonGroup>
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
#include <QJsonArray>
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
#include <limits>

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

QString sourceDetails(const SourceSnapshot &source) {
    QStringList lines;
    if (!source.description.isEmpty())
        lines << source.description;
    if (!source.scans.isEmpty())
        lines << ProjectWindow::tr("扫描 %1").arg(source.scans.join(", "));
    if (!source.crystal.isEmpty())
        lines << ProjectWindow::tr("晶体 %1").arg(source.crystal);
    else if (!source.module.isEmpty())
        lines << ProjectWindow::tr("模组 %1").arg(source.module);
    if (source.q)
        lines << QStringLiteral("q = %1 Å⁻¹").arg(*source.q, 0, 'f', 4);
    if (source.dq)
        lines << QStringLiteral("Δq = %1 Å⁻¹").arg(*source.dq, 0, 'f', 4);
    if (source.normalizeXrs)
        lines << (*source.normalizeXrs ? ProjectWindow::tr("XRS 已按 I₀ 归一化") : ProjectWindow::tr("XRS 未按 I₀ 归一化"));
    return lines.join('\n');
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
        caption_ = overviewCaption(entry);
        setAccessibleName(caption_);
        setToolTip(caption_);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMinimumSize(120, 154);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        const auto scale = std::min(width() / 480., height() / 365.);
        painter.translate((width() - 480 * scale) / 2, (height() - 365 * scale) / 2);
        painter.scale(scale, scale);
        chart_.paintOverview(painter, QSizeF(480, 365));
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
    auto draft = CompareProject::create(embedded_ ? tr("数据比较") : tr("未命名项目"));
    if (embedded_)
        draft.groups.front().name = tr("能区 %1").arg(1);
    if (!overview_)
        draft.groups.front().comparison.mode = ComparisonMode(viewMode_);
    resetProject(std::move(draft), {});
    if (!embedded_)
        changed();
    groupName_->setFocus();
}

void ProjectWindow::chooseProject() {
    if (busy_)
        return;
    const auto path = QFileDialog::getOpenFileName(this, embedded_ ? tr("导入旧版比较文件") : tr("打开项目"),
                                                  embedded_ ? hostFolder_ : QFileInfo(path_).absolutePath(),
                                                  embedded_ ? tr("旧版比较文件 (*.compare.json)") :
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
        feedback(embedded_ ? tr("导入比较文件失败：%1").arg(error) : tr("打开项目失败：%1").arg(error), true);
        return false;
    }
    if (embedded_) {
        // Import a copy. Never make a legacy project the host's save target.
        if (project_ && (dirty_ || !project_->attachments.isEmpty() ||
            std::any_of(project_->groups.cbegin(), project_->groups.cend(),
                        [](const EnergyGroup &entry) { return !entry.series.isEmpty(); }))) {
            auto merged = *project_;
            for (auto &entry : loaded.groups) {
                const bool active = loaded.activeGroup == entry.id;
                entry.id = newId();
                if (active)
                    merged.activeGroup = entry.id;
                const auto base = entry.name;
                int index = 2;
                while (std::any_of(merged.groups.cbegin(), merged.groups.cend(),
                                   [&](const auto &existing) { return existing.name == entry.name; }))
                    entry.name = base + " (" + QString::number(index++) + ')';
                merged.groups.append(std::move(entry));
            }
            merged.attachments += loaded.attachments;
            merged.sourceCache.insert(loaded.sourceCache);
            loaded = std::move(merged);
        }
        restoreComparison(std::move(loaded));
        changed();
        return true;
    }
    resetProject(std::move(loaded), QFileInfo(path).absoluteFilePath());
    auto paths = settings_.value("compare/recentProjects").toStringList();
    paths.removeAll(path_);
    paths.prepend(path_);
    settings_.setValue("compare/recentProjects", paths);
    updateRecent();
    loadSources();
    return true;
}

void ProjectWindow::loadSources() {
    QStringList sources;
    for (const auto &entry : std::as_const(project_->groups))
        for (const auto &series : entry.series)
            if (!series.source)
                sources.append(series.sourcePath);
    addFiles(sources, true);
}

void ProjectWindow::restoreComparison(CompareProject comparison, bool overview, const QJsonObject &views) {
    comparison.name = tr("数据比较");
    overview_ = overview;
    resetProject(std::move(comparison), {}, views);
    loadSources();
}

QJsonObject ProjectWindow::comparisonState() const {
    if (!project_)
        return {};
    auto state = project_->state();
    state["overview"] = overview_;
    QJsonObject views;
    for (auto it = sessions_.cbegin(); it != sessions_.cend(); ++it) {
        if (it->selected.isEmpty() && !it->view)
            continue;
        QJsonObject item{{"selected", QJsonArray::fromStringList(it->selected)}, {"anchor", it->anchor}};
        if (it->view) {
            const auto &view = *it->view;
            item["zoom"] = QJsonArray{view.x.low, view.x.high, view.y.low, view.y.high};
        }
        views.insert(it.key(), item);
    }
    if (!views.isEmpty())
        state["views"] = views;
    return state;
}

void ProjectWindow::setHostContext(const QString &caption, const QString &folder) {
    hostCaption_ = caption;
    hostFolder_ = folder;
    title();
}

void ProjectWindow::markStored() {
    dirty_ = false;
    title();
}

void ProjectWindow::resetProject(CompareProject project, const QString &path, const QJsonObject &views) {
    closeImport();
    project_ = std::move(project);
    path_ = path;
    dirty_ = false;
    saveError_.clear();
    retryPath_.clear();
    issues_.clear();
    sessions_.clear();
    // Restore view-only state by stable IDs. A missing or outdated selection
    // must never disable an otherwise usable spectrum.
    for (const auto &entry : std::as_const(project_->groups)) {
        const auto saved = views.value(entry.id).toObject();
        if (saved.isEmpty())
            continue;
        auto &session = sessions_[entry.id];
        QSet<QString> ids;
        for (const auto &curve : entry.series)
            ids.insert(curve.id);
        session.anchor = saved["anchor"].toString();
        if (!ids.contains(session.anchor))
            session.anchor.clear();
        for (const auto &id : saved["selected"].toArray())
            if (ids.remove(id.toString()))
                session.selected.append(id.toString());
        const auto zoom = saved["zoom"].toArray();
        if (zoom.size() == 4 && std::all_of(zoom.cbegin(), zoom.cend(), [](const auto &v) { return v.isDouble(); })) {
            const RootCanvas::View view{{zoom[0].toDouble(), zoom[1].toDouble()}, {zoom[2].toDouble(), zoom[3].toDouble()}};
            if (view.x.valid() && view.y.valid())
                session.view = view;
        }
    }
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
    // The stacked editor is shown again on every return from the browser.
    // Only the standalone window needs a second layout after its first resize.
    if (project_ && !embedded_)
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
    return embedded_ || !dirty_ || save();
}

bool ProjectWindow::save(bool asNew) {
    if (embedded_ || !project_)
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
    if (embedded_)
        emit comparisonEdited();
    else
        autosave_->start(immediate ? 0 : 500);
}

void ProjectWindow::title() {
    if (embedded_) {
        projectName_->setText(hostCaption_);
        projectName_->setToolTip(hostCaption_);
        UiTheme::setTone(savedState_, dirty_ ? UiTheme::Tone::Warning : UiTheme::Tone::Neutral);
        savedState_->setText(dirty_ ? tr("未保存 · Ctrl+S") : tr("随主程序保存"));
        return;
    }
    setWindowTitle(project_ ? tr("%1[*] — XRICompare").arg(project_->name) : QStringLiteral("XRICompare"));
    setWindowModified(dirty_);
    projectName_->setText(project_ ? project_->name : QString{});
    projectName_->setToolTip(projectName_->text());
    UiTheme::setTone(savedState_, dirty_ ? UiTheme::Tone::Warning : UiTheme::Tone::Ready);
    savedState_->setText(dirty_ ? tr("未保存") : tr("已保存"));
}

bool ProjectWindow::prepareToClose() {
    if (!finishPending())
        return false;
    if (!embedded_ || project_)
        storeLayout();
    return true;
}

void ProjectWindow::closeEvent(QCloseEvent *event) {
    event->setAccepted(prepareToClose());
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
    if (!embedded_)
        settings_.setValue("compare/layout/geometry", saveGeometry());
    settings_.setValue("compare/layout/leftWidth", leftWidth_);
    settings_.setValue("compare/layout/rightWidth", rightWidth_);
    settings_.setValue("compare/layout/leftCollapsed", leftCollapsed_);
    settings_.setValue("compare/layout/rightCollapsed", rightCollapsed_);
    settings_.setValue("compare/layout/viewIndex", viewMode_);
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
    if (field == "energyShift")
        resolveWindow(*group());
    commit(std::move(before), project_->activeGroup + '/' + ids.join('/') + '/' + field);
}

void ProjectWindow::addGroup() {
    if (!project_ || busy_)
        return;
    auto before = snapshot();
    auto &entry = project_->addGroup();
    if (embedded_)
        entry.name = tr("能区 %1").arg(project_->groups.size());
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
    if (ids.isEmpty() ||
        QMessageBox::question(
            this, (embedded_ ? tr("删除能区") : tr("删除能区组")),
            (embedded_ ? tr("删除选中的 %1 个能区？") : tr("删除选中的 %1 个能区组？")).arg(ids.size()),
            QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes)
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
        active->comparison.reference = active->series.isEmpty() ? QString{} : active->series.first().id;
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
            feedback((embedded_ ? tr("先添加另一个能区。") : tr("先添加另一个能区组。")));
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
    {
        const QSignalBlocker block(seriesList_);
        for (int i = 0; i < seriesList_->count(); ++i) {
            auto *item = seriesList_->item(i);
            item->setSelected(ids.contains(itemId(item)));
            if (ids.size() == 1 && item->isSelected() && !item->isHidden())
                seriesList_->scrollToItem(item);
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
    connect(menu->addAction((embedded_ ? tr("删除能区") : tr("删除能区组"))), &QAction::triggered, this,
            &ProjectWindow::deleteGroups);
    menu->popup(groups_->viewport()->mapToGlobal(point));
}

void ProjectWindow::showOnlySelected(bool all) {
    const auto ids = selected();
    if (!group() || busy_ || (!all && ids.isEmpty()))
        return;
    updateGroup(all ? "showAll" : "isolate", [=](EnergyGroup &entry) {
        for (auto &series : entry.series)
            series.visible = all || ids.contains(series.id);
    });
}

void ProjectWindow::sortByMomentum() {
    if (!group() || busy_)
        return;
    updateGroup("sortQ", [](EnergyGroup &entry) {
        const auto momentum = [](const SpectrumSeries &series) {
            return series.source && series.source->q ? *series.source->q : std::numeric_limits<double>::infinity();
        };
        std::stable_sort(entry.series.begin(), entry.series.end(), [&](const SpectrumSeries &a, const SpectrumSeries &b) {
            return momentum(a) < momentum(b);
        });
    });
}

void ProjectWindow::compareWith(const QString &id, ComparisonMode mode) {
    if (!group() || busy_)
        return;
    viewMode_ = int(mode);
    settings_.setValue("compare/layout/viewIndex", viewMode_);
    session().view.reset();
    updateGroup("comparison", [=](EnergyGroup &entry) {
        entry.comparison.mode = mode;
        entry.comparison.reference = id;
        if (mode == ComparisonMode::Difference)
            entry.plot.logY = false;
    });
}

void ProjectWindow::seriesContext(QListWidget *list, QPoint point) {
    const auto id = itemId(list->itemAt(point));
    if (id.isEmpty())
        return;
    if (!selected().contains(id))
        selectSeries(id, Qt::NoModifier);
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (selected().size() == 1) {
        connect(named(menu->addAction(tr("以此谱为参考作差")), "ReferenceDifference"), &QAction::triggered,
                this, [this, id] { compareWith(id, ComparisonMode::Difference); });
        connect(named(menu->addAction(tr("以此谱为参考求比值")), "ReferenceRatio"), &QAction::triggered,
                this, [this, id] { compareWith(id, ComparisonMode::Ratio); });
        menu->addSeparator();
        connect(menu->addAction(tr("重命名")), &QAction::triggered, this, [this] {
            if (rightPanel_->isHidden())
                togglePanel(false);
            seriesName_->setFocus();
            seriesName_->selectAll();
        });
    }
    connect(menu->addAction(tr("只看选中")), &QAction::triggered, this, [this] { showOnlySelected(false); });
    connect(menu->addAction(tr("显示全部")), &QAction::triggered, this, [this] { showOnlySelected(true); });
    menu->addSeparator();
    connect(menu->addAction(tr("移除")), &QAction::triggered, this, &ProjectWindow::removeSeries);
    auto *destinations = menu->addMenu((embedded_ ? tr("复制到其他能区") : tr("复制到其他能区组")));
    for (const auto &entry : std::as_const(project_->groups))
        if (entry.id != project_->activeGroup)
            connect(destinations->addAction(entry.name), &QAction::triggered, this, [this, id = entry.id] { copySeries(id); });
    destinations->setEnabled(!destinations->isEmpty());
    menu->popup(list->viewport()->mapToGlobal(point));
}

void ProjectWindow::setViewMode(int index) {
    if (updating_ || !group() || index < 0 || index > overviewIndex)
        return;
    viewMode_ = index;
    overview_ = index == overviewIndex;
    settings_.setValue("compare/layout/viewIndex", viewMode_);
    if (!overview_ && group()->comparison.mode != ComparisonMode(index)) {
        QString reference = group()->comparison.reference;
        if (usesReference(ComparisonMode(index))) {
            const auto ids = selected();
            for (const auto &curve : canvas_->curves()) {
                if (!curve.error.isEmpty())
                    continue;
                if (reference.isEmpty() && curve.style.visible)
                    reference = curve.style.id;
                if (group()->comparison.reference.isEmpty() && ids.size() == 1 && ids.first() == curve.style.id)
                    reference = curve.style.id;
            }
            compareWith(reference, ComparisonMode(index));
            return;
        }
        session().view.reset();
        updateGroup("comparison", [index](EnergyGroup &entry) {
            entry.comparison.mode = ComparisonMode(index);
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
            return RootCanvas::bandRange(entry, band);
    return {};
}

QString ProjectWindow::postOrderName(int order) const {
    return order == 0 ? tr("常数") : order == 1 ? tr("一次") : tr("二次");
}

void ProjectWindow::showEdgeFits() {
    if (!group())
        return;
    const auto curves = canvas_->curves();
    auto *dialog = named(new QDialog(this), "EdgeFitDialog");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("原谱与跳高拟合"));
    dialog->resize(QSize(880, 600).boundedTo(window()->size() - QSize(36, 56)));
    auto *layout = new QVBoxLayout(dialog);
    auto *choice = named(new QComboBox(dialog), "EdgeFitSpectrum");
    choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    for (qsizetype i = 0; i < curves.size(); ++i)
        if (curves[i].effective.settings.mode == NormalizationMode::EdgeJump && !curves[i].energy.isEmpty())
            choice->addItem(curves[i].style.plotLabel(), int(i));
    layout->addWidget(choice);
    auto *values = named(new QLabel(dialog), "EdgeFitValues");
    values->setWordWrap(true);
    values->setTextFormat(Qt::PlainText);
    values->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(values);
    auto *preview = named(new RootCanvas(dialog), "EdgeFitCanvas");
    layout->addWidget(preview, 1);
    auto *details = named(new QLabel(dialog), "EdgeFitDetails");
    details->setTextFormat(Qt::PlainText);
    details->setWordWrap(true);
    layout->addWidget(details);
    auto *footer = new QHBoxLayout;
    auto *readout = new QLabel(dialog);
    footer->addWidget(readout, 1);
    auto *close = new QPushButton(tr("关闭"), dialog);
    footer->addWidget(close);
    layout->addLayout(footer);
    connect(close, &QPushButton::clicked, dialog, &QDialog::accept);
    connect(preview, &RootCanvas::cursorMoved, readout, &QLabel::setText);
    connect(preview, &RootCanvas::resetRequested, dialog, [preview] { preview->setView(std::nullopt); });
    const auto render = [this, choice, preview, values, details, curves, title = figureTitle(*group())] {
        const auto &curve = curves[choice->currentData().toInt()];
        preview->setEdgePreview(curve, title);
        QStringList info;
        if (const auto &fit = curve.normalized.fit) {
            values->setText(tr("E₀ = %1 eV    边前 = %2    边后 = %3    跳高 = %4")
                .arg(fit->e0, 0, 'g', 9).arg(fit->preAtE0, 0, 'g', 7)
                .arg(fit->post(fit->e0), 0, 'g', 7).arg(fit->jump, 0, 'g', 7));
            info << tr("边前直线（%1 点） · 扣除边前后做%2拟合（%3 点） · 虚线为外推，橙色线段为跳高。")
                .arg(fit->preCount).arg(postOrderName(fit->order)).arg(fit->postCount);
            if (curve.error.isEmpty())
                info << tr("按直线估计，边后区内扣除边前后的强度变化相当于跳高的 %1%。")
                    .arg(100 * fit->postDrift / fit->jump, 0, 'f', 1);
        } else {
            values->clear();
        }
        if (!curve.error.isEmpty())
            info << curve.error;
        UiTheme::setTone(details, curve.error.isEmpty() ? UiTheme::Tone::Neutral : UiTheme::Tone::Error);
        details->setText(info.join('\n'));
    };
    if (choice->count() == 0) {
        dialog->deleteLater();
        return;
    }
    connect(choice, &QComboBox::currentIndexChanged, dialog, render);
    render();
    dialog->open();
}

void ProjectWindow::updateBandReadouts(const EnergyGroup &entry) {
    for (int i = 0; i < RootCanvas::BandCount; ++i)
        bandLabels_[i]->setText(rangeText(RootCanvas::bandRange(entry, RootCanvas::Band(i))));

    const bool jump = entry.normalization.jump();
    const auto &curves = canvas_->curves();
    jumpStatus_->setVisible(jump);
    inspectFits_->setVisible(entry.normalization.mode == NormalizationMode::EdgeJump);
    inspectFits_->setEnabled(std::any_of(curves.begin(), curves.end(), [](const PreparedSeries &curve) {
        return curve.effective.settings.mode == NormalizationMode::EdgeJump && !curve.energy.isEmpty();
    }));
    if (!jump)
        return;
    QString message = entry.normalization.mode == NormalizationMode::MeanJump
        ? tr("保留旧算法。选“0–1（跳高）”改用吸收谱拟合。")
        : tr("拖动色带或双击区间调整能量范围。");
    bool invalid = false;
    QStringList fitted;
    std::optional<int> order;
    for (const auto &curve : curves) {
        if (!curve.effective.settings.jump())
            continue;
        if (!curve.normalized.error.isEmpty()) {
            message = tr("%1：%2").arg(curve.style.displayName, curve.normalized.error);
            invalid = true;
            break;
        }
        if (const auto &fit = curve.normalized.fit) {
            if (!order) {
                fitted << tr("边前直线 · 边后%1").arg(postOrderName(fit->order));
                order = fit->order;
            } else if (*order != fit->order) {
                fitted.front() = tr("边前直线 · 边后阶数因谱而异");
            }
            if (curves.size() <= 3)
                fitted << tr("%1   E₀ %2 eV   跳高 %3")
                    .arg(jumpStatus_->fontMetrics().elidedText(curve.style.displayName, Qt::ElideRight, 75))
                    .arg(fit->e0, 0, 'g', 7).arg(fit->jump, 0, 'g', 5);
        } else if (curves.size() == 1 && !curve.normalized.values.isEmpty())
            message = tr("跳高 = %1").arg(curve.normalized.divisor, 0, 'g', 6) + '\n' + message;
    }
    if (!invalid && !fitted.isEmpty()) {
        if (entry.normalization.larchSampling)
            fitted.front() += QStringLiteral(" · Larch");
        message = fitted.join('\n');
    }
    UiTheme::setTone(jumpStatus_, invalid ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
    jumpStatus_->setText(message);
}

void ProjectWindow::setBand(EnergyGroup &entry, RootCanvas::Band band, Range value) const {
    if (band == RootCanvas::Window) {
        entry.window = value;
        entry.autoWindow = false;
    } else if (band == RootCanvas::PreEdge) {
        if (entry.normalization.mode == NormalizationMode::EdgeStep)
            entry.normalization.edge = value;
        else
            entry.normalization.preEdge = value;
    } else if (band == RootCanvas::PostEdge) {
        entry.normalization.postEdge = value;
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
        if (widget && widget != this && isVisible() && isAncestorOf(widget) && widget->window() == window()) {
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
        for (int i = 0; i < RootCanvas::BandCount; ++i)
            if (watched == bandLabels_[i]) {
                editBand(RootCanvas::Band(i), static_cast<QMouseEvent *>(event)->globalPosition().toPoint());
                return true;
            }
        for (int i = 1; i <= 2; ++i)
            if (watched == splitter_->handle(i)) {
                togglePanel(i == 1);
                return true;
            }
    }
    if (event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        for (int i = 0; i < RootCanvas::BandCount; ++i) {
            if (watched != bandLabels_[i])
                continue;
            if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
                editBand(RootCanvas::Band(i), bandLabels_[i]->mapToGlobal(bandLabels_[i]->rect().center()));
                return true;
            }
            if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
                moveBand(RootCanvas::Band(i), (key->key() == Qt::Key_Up ? 1 : -1) *
                         (key->modifiers().testFlag(Qt::ShiftModifier) ? 2. : .2));
                return true;
            }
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
    if (settingsAction_)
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
    if (busy_)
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
    openPaths(paths);
}

void ProjectWindow::dragEnterEvent(QDragEnterEvent *event) {
    const auto urls = event->mimeData()->urls();
    if (!busy_ && std::any_of(urls.cbegin(), urls.cend(),
            [](const QUrl &url) { return url.isLocalFile(); }))
        event->acceptProposedAction();
}

void ProjectWindow::dropEvent(QDropEvent *event) {
    QStringList paths;
    for (const auto &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    if (browsingSamples() && paths.size() == 1 && QFileInfo(paths.first()).isDir()) {
        emit sampleDirectoryDropped(paths.first());
        event->acceptProposedAction();
    } else if (openPaths(paths))
        event->acceptProposedAction();
}

bool ProjectWindow::openPaths(const QStringList &paths, const QHash<QString, QString> &sampleLabels,
                              const QHash<QString, QString> &projectPaths) {
    if (paths.isEmpty() || busy_)
        return false;
    if (embedded_ && paths.size() == 1 && (paths.first().endsWith(".xri", Qt::CaseInsensitive) ||
                                           paths.first().endsWith(".sample.json", Qt::CaseInsensitive) ||
                                           paths.first().endsWith(".workspace.json", Qt::CaseInsensitive))) {
        emit sessionOpenRequested(paths.first());
        return true;
    }
    if (paths.size() == 1 && paths.first().endsWith(".compare.json", Qt::CaseInsensitive) &&
        QFileInfo(paths.first()).isFile() && !SpectrumFile::hasHeader(paths.first()))
        return openProject(paths.first());
    if (!project_)
        startProject();
    if (!group())
        addGroup();
    if (!group())
        return false;
    showSampleBrowser(false);
    if (sampleLabels.isEmpty())
        addFiles(paths);
    else
        scanImport(paths, sampleLabels, projectPaths);
    return true;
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
        const Range span{file->energy.front() + series.energyShiftEv, file->energy.back() + series.energyShiftEv};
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
    const auto &curves = canvas_->curves();
    const bool haveQ = std::any_of(curves.cbegin(), curves.cend(), [](const PreparedSeries &curve) {
        return curve.style.source && curve.style.source->q;
    });
    const auto current = group() ? group()->id : QString{};
    if (seriesList_->property("group").toString() != current) {
        seriesList_->setProperty("group", current);
        seriesFilter_->clear();
        seriesList_->clear();
    }
    browserPanel_->setVisible(!overview_ && (curves.size() >= 5 || (haveQ && curves.size() > 1)));
    sortQ_->setVisible(haveQ);
    while (seriesList_->count() > curves.size())
        delete seriesList_->takeItem(seriesList_->count() - 1);
    int index = 0;
    for (const auto &curve : canvas_->curves()) {
        const auto &entry = curve.style;
        auto *item = new QListWidgetItem(seriesBar_);
        item->setData(Qt::UserRole, entry.id);
        auto notes = curve.warnings;
        if (!curve.error.isEmpty())
            notes.prepend(curve.error);
        const bool warning = !notes.isEmpty();
        QStringList tooltip{entry.displayName, entry.channel};
        if (entry.source) {
            const auto details = sourceDetails(*entry.source);
            if (!details.isEmpty())
                tooltip.append(details);
        }
        tooltip.append(entry.source && entry.source->inProject() ? tr("项目内谱线快照") : entry.sourcePath);
        item->setToolTip((tooltip + notes).join('\n'));
        auto *line = index < seriesList_->count() ? seriesList_->item(index) : new QListWidgetItem(seriesList_);
        ++index;
        line->setData(Qt::UserRole, entry.id);
        line->setData(Qt::UserRole + 1, tooltip.join(' '));
        line->setToolTip(item->toolTip());
        const auto qText = entry.source && entry.source->q
            ? QStringLiteral("   q %1").arg(*entry.source->q, 0, 'f', 2) : QString{};
        line->setText((warning ? QStringLiteral("⚠ ") : QString{}) + entry.displayName + qText);
        line->setCheckState(entry.visible ? Qt::Checked : Qt::Unchecked);
        line->setSelected(ids.contains(entry.id));
        item->setData(Qt::AccessibleTextRole, entry.displayName + (warning ? tr("，有问题") : QString{}));
        item->setSizeHint(QSize(std::clamp(seriesBar_->fontMetrics().horizontalAdvance(entry.displayName) + 53, 96, 188), 30));
        auto *chip = named(new QWidget(seriesBar_), "SeriesChip");
        auto *layout = new QHBoxLayout(chip);
        layout->setContentsMargins(5, 0, 5, 0);
        chip->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *color = new QLabel(chip);
        QPixmap swatch(12, 12);
        swatch.fill(QColor(entry.colorKey));
        line->setIcon(QIcon(swatch));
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
        if (!ids.isEmpty() && entry.id == ids.last())
            seriesBar_->setCurrentItem(item, QItemSelectionModel::NoUpdate);
    }
    filterSeries();
    sizeSeriesBar();
}

void ProjectWindow::filterSeries() {
    const auto text = seriesFilter_->text().trimmed();
    int matches = 0, visible = 0;
    for (int i = 0; i < seriesList_->count(); ++i) {
        auto *item = seriesList_->item(i);
        const bool match = item->data(Qt::UserRole + 1).toString().contains(text, Qt::CaseInsensitive);
        item->setHidden(!match);
        matches += match;
        visible += item->checkState() == Qt::Checked;
    }
    browserCount_->setText(tr("谱线 %1 / %2 · 显示 %3").arg(matches).arg(seriesList_->count()).arg(visible));
    showAll_->setEnabled(visible < seriesList_->count());
    if (!updating_ && !text.isEmpty())
        seriesList_->clearSelection();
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

void ProjectWindow::previewImport(const ImportRow *entry, const QString &name) {
    // The preview has its own canvas. It never enters the project, undo history, or export.
    if (!entry || !group() || !group()->series.isEmpty() || overview_ || !entry->range()) {
        if (!previewCanvas_->curves().isEmpty()) {
            previewCanvas_->setData({}, {});
            loadView();
        }
        return;
    }
    EnergyGroup preview;
    preview.name = QStringLiteral("Import preview");
    preview.window = *entry->range();
    preview.normalization.mode = NormalizationMode::None;
    SpectrumSeries trace;
    trace.id = QStringLiteral("preview");
    trace.sourcePath = entry->source.path;
    trace.source = entry->source;
    trace.channel = entry->column;
    trace.displayName = name;
    trace.colorKey = QStringLiteral("#1267ac");
    trace.available = true;
    preview.series.append(trace);
    previewCanvas_->setView({});
    previewCanvas_->setData(preview, prepare(preview, {{trace.dataKey(), entry->spectrum}}));
    QStringList details{tr("导入预览 · 原始强度"), name, rangeText(preview.window),
                        tr("%1 个能量点").arg(entry->spectrum.energy.size())};
    const auto metadata = sourceDetails(entry->source);
    if (!metadata.isEmpty())
        details << metadata;
    details << QFileInfo(entry->source.path).fileName() << tr("切换清单行可预览其他谱。点击「导入所选」后再应用归一化。");
    previewDetails_->setText(details.join("\n\n"));
    loadView();
}

void ProjectWindow::loadView() {
    const QScopedValueRollback<bool> guard(updating_, true);
    const auto *active = group();
    const bool preview = active && active->series.isEmpty() && !overview_ && !previewCanvas_->curves().isEmpty();
    const bool plot = active && !overview_ && !preview;
    view_->setEnabled(active && !preview);
    view_->setVisible(!preview);
    if (preview)
        views_->setCurrentWidget(previewCanvas_);
    else
        views_->setCurrentIndex(overview_ && active ? 1 : 0);
    if (preview)
        inspector_->setCurrentWidget(previewDetails_);
    else if (inspector_->currentWidget() == previewDetails_)
        inspector_->setCurrentIndex(0);
    seriesBar_->setVisible(plot);
    view_->setCurrentIndex(overview_ ? overviewIndex : viewMode_);
    step_->setVisible(plot && active->comparison.mode == ComparisonMode::Waterfall);
    reference_->setVisible(plot && usesReference(active->comparison.mode));
    for (auto *widget : {autoScale_, log_, grid_})
        widget->setVisible(plot);
    findChild<QToolButton *>("ResetView")->setVisible(plot);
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
    if (settingsAction_)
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
    groupTitle_->setText(active->figure.title);
    groupTitle_->setPlaceholderText(automaticFigureTitle(*active));
    int paletteIndex = int(active->palette);
    for (qsizetype i = 0; i < active->series.size(); ++i)
        if (QColor(active->series[i].colorKey) != RootStyle::seriesColor(i, active->palette)) {
            paletteIndex = -1;
            break;
        }
    palette_->setCurrentIndex(paletteIndex);
    const auto &normalization = active->normalization;
    const bool legacy = normalization.mode == NormalizationMode::EdgeStep;
    const bool jump = normalization.jump();
    const bool fit = normalization.mode == NormalizationMode::EdgeJump;
    mode_->button(int(NormalizationMode::EdgeStep))->setVisible(legacy);
    mode_->button(int(NormalizationMode::MeanJump))->setVisible(normalization.mode == NormalizationMode::MeanJump);
    mode_->button(int(normalization.mode))->setChecked(true);
    normalizationForm_->setRowVisible(bandLabels_[RootCanvas::PreEdge], jump || legacy);
    normalizationForm_->setRowVisible(bandLabels_[RootCanvas::PostEdge], jump);
    normalizationForm_->setRowVisible(edgeEnergy_, fit);
    normalizationForm_->setRowVisible(postOrder_, fit);
    edgeEnergy_->setText(normalization.e0 ? QString::number(*normalization.e0, 'g', 12) : QString{});
    postOrder_->setCurrentIndex(postOrder_->findData(normalization.postOrder.value_or(-1)));
    resetEdges_->setVisible(jump && (normalization.preEdge || normalization.postEdge));
    updateBandReadouts(*active);
    const bool areaMode = normalization.mode == NormalizationMode::Area;
    percent_->setVisible(areaMode);
    percent_->setChecked(active->normalization.percent);
    groupArea_->setVisible(areaMode);
    groupArea_->setText(tr("A = —"));
    QVector<SourceSnapshot> groupSources;
    for (const auto &entry : active->series)
        if (entry.source)
            groupSources.append(*entry.source);
    QStringList groupNotes;
    if (const auto extent = groupExtent(*active))
        groupNotes.append(extent->valid()
                              ? (embedded_ ? tr("共有能区 %1") : tr("组内交集 %1")).arg(rangeText(*extent))
                              : (embedded_ ? tr("所选谱没有共有能区") : tr("组内能区不相交")));
    if (mixedI0(groupSources))
        groupNotes.append(i0Warning());
    groupImportWarning_->setText(groupNotes.join('\n'));
    groupImportWarning_->setVisible(!groupNotes.isEmpty());
    automaticWindow_->setChecked(active->autoWindow);
    baseline_->setChecked(active->normalization.baselineEnabled);
    advancedForm_->setRowVisible(baseline_, !fit);
    advancedForm_->setRowVisible(larchSampling_, fit);
    larchSampling_->setChecked(normalization.larchSampling);
    advancedForm_->setRowVisible(bandLabels_[RootCanvas::Baseline], !fit);
    const auto overrides = std::count_if(active->series.cbegin(), active->series.cend(),
        [](const SpectrumSeries &entry) { return entry.normalizationOverride.has_value(); });
    overrideCount_->setVisible(overrides > 0);
    overrideCount_->setText(
        (embedded_ ? tr("%1 条谱保留了旧版的独立归一化设置。") : tr("%1 条谱保留旧项目中的归一化覆盖。"))
            .arg(overrides));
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
    isolate_->setEnabled(!ids.isEmpty() && ids.size() < active->series.size());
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
    if (active->series.isEmpty() && !overview_ && !previewCanvas_->curves().isEmpty())
        inspector_->setCurrentWidget(previewDetails_);
    else
        inspector_->setCurrentIndex(first ? 1 : 0);
    if (!first)
        return;
    const auto &entry = first->style;
    const bool single = ids.size() == 1;
    seriesName_->setEnabled(single);
    seriesName_->setText(single ? entry.displayName : tr("已选 %1 条").arg(ids.size()));
    legendName_->setEnabled(single);
    legendName_->setText(single ? entry.legend : QString{});
    legendName_->setPlaceholderText(single ? first->figureLabel : QString{});
    channel_->clear();
    const auto found = files_.constFind(entry.dataKey());
    if (found != files_.cend()) {
        for (const auto &column : found->channels) {
            // A crystal's momentum belongs to its detector, not to an arbitrary sibling column.
            if (entry.source && !entry.source->detectorGroup.isEmpty()) {
                if (groupFor(column) != entry.source->detectorGroup)
                    continue;
            } else if (entry.source && !entry.source->crystal.isEmpty() && column != entry.channel) {
                continue;
            }
            channel_->addItem(column);
        }
    }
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
    energyShift_->setValue(entry.energyShiftEv);
    const auto mixed = [&](auto member) {
        return std::any_of(canvas_->curves().cbegin(), canvas_->curves().cend(), [&](const PreparedSeries &curve) {
            return ids.contains(curve.style.id) && curve.style.*member != entry.*member;
        });
    };
    smoothing_->setCurrentIndex(mixed(&SpectrumSeries::smoothingWindow) ? -1 : smoothing_->findData(entry.smoothingWindow));
    smoothingOrder_->setCurrentIndex(mixed(&SpectrumSeries::smoothingOrder) ? -1 : smoothingOrder_->findData(entry.smoothingOrder));
    smoothingOrder_->setEnabled(smoothing_->currentIndex() != 0);
    originalPoints_->setVisible(smoothing_->currentIndex() != 0);
    originalPoints_->setEnabled(!usesReference(active->comparison.mode));
    const auto mixedPoints = mixed(&SpectrumSeries::showOriginalPoints);
    originalPoints_->setTristate(mixedPoints);
    originalPoints_->setCheckState(mixedPoints ? Qt::PartiallyChecked : entry.showOriginalPoints ? Qt::Checked : Qt::Unchecked);
    const auto visibility = std::count_if(canvas_->curves().cbegin(), canvas_->curves().cend(), [&ids](const PreparedSeries &curve) {
        return ids.contains(curve.style.id) && curve.style.visible;
    });
    visible_->setTristate(visibility > 0 && visibility < ids.size());
    visible_->setCheckState(visibility == ids.size() ? Qt::Checked : visibility == 0 ? Qt::Unchecked : Qt::PartiallyChecked);
    const bool snapshot = entry.source && entry.source->inProject();
    source_->setVisible(single);
    reloadSource_->setVisible(single && !snapshot);
    source_->setProperty("path", snapshot ? QString{} : entry.sourcePath);
    if (snapshot) {
        source_->setText(tr("项目内谱线快照"));
        source_->setToolTip(entry.source->description.isEmpty()
            ? tr("保留比较时的数值。更新分析后，可从谱线浏览器添加新结果。") : entry.source->description);
    } else {
        labelLink(source_, QFileInfo(entry.sourcePath).fileName());
        source_->setToolTip(entry.sourcePath);
    }
    seriesDetails_->setText(entry.source ? sourceDetails(*entry.source) : QString{});
    seriesDetails_->setVisible(single && !seriesDetails_->text().isEmpty());
    coverage_->setVisible(single);
    coverage_->setText(tr("覆盖率 %1%").arg(first->normalized.coverage * 100, 0, 'f', 1));
    seriesArea_->setVisible(single && std::isfinite(first->normalized.area));
    seriesArea_->setText(tr("A = %1").arg(first->normalized.area, 0, 'g', 5));
    if (const auto &edgeFit = first->normalized.fit)
        seriesArea_->setText(tr("E₀ = %1 eV\n边前直线 · 边后%2\n跳高 = %3")
            .arg(edgeFit->e0, 0, 'g', 9).arg(postOrderName(edgeFit->order)).arg(edgeFit->jump, 0, 'g', 7));
    else if (first->effective.settings.mode == NormalizationMode::MeanJump && !first->normalized.values.isEmpty())
        seriesArea_->setText(tr("边前均值 = %1\n边后均值 = %2\n跳高 = %3")
            .arg(first->normalized.preMean, 0, 'g', 6).arg(first->normalized.postMean, 0, 'g', 6)
            .arg(first->normalized.divisor, 0, 'g', 6));
    seriesError_->setVisible(single);
    auto notes = first->warnings;
    if (!first->error.isEmpty())
        notes.prepend(first->error);
    seriesError_->setText(notes.join('\n'));
}
} // namespace compare
