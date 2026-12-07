#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QProgressBar>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSet>
#include <QTableWidget>
#include <QTimer>
#include <QtConcurrentRun>
#include <algorithm>

namespace compare {
namespace {
const QString unclassified = QStringLiteral("@unclassified");
const QString createGroup = QStringLiteral("@new");
const QString newPrefix = QStringLiteral("@new:");
QString spanText(Range range) {
    return QStringLiteral("%1 – %2 eV").arg(range.low, 0, 'g', 10).arg(range.high, 0, 'g', 10);
}

bool overlaps(Range a, Range b) {
    return std::max(a.low, b.low) < std::min(a.high, b.high);
}

QString productLabel(Product product) {
    switch (product) {
    case Product::Stack: return QCoreApplication::translate("CompareImport", "谱叠");
    case Product::NearEdge: return QCoreApplication::translate("CompareImport", "近边表");
    case Product::Attachment: return QCoreApplication::translate("CompareImport", "附件");
    case Product::Unknown: return QCoreApplication::translate("CompareImport", "未识别");
    }
    return {};
}

struct Target {
    QString id, name;
    std::optional<Range> window;
    QVector<SourceSnapshot> sources;
};
}

class ImportDrawer final : public QDockWidget {
public:
    ImportDrawer(QVector<ImportRow> entries, ProjectWindow *owner,
                 std::function<void(QVector<ImportRow>, QStringList)> submit)
        : QDockWidget(QCoreApplication::translate("CompareImport", "导入清单"), owner),
          submit_(std::move(submit)) {
        setObjectName("ImportDrawer");
        setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
        setFeatures(QDockWidget::DockWidgetClosable);
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        table_ = ui::named(new QTableWidget(0, 8, page), "ImportTable");
        table_->setHorizontalHeaderLabels({
            QCoreApplication::translate("CompareImport", "名称"), QCoreApplication::translate("CompareImport", "类型"),
            QCoreApplication::translate("CompareImport", "能区 / 来源"), QCoreApplication::translate("CompareImport", "点数"),
            QCoreApplication::translate("CompareImport", "能量范围"), QCoreApplication::translate("CompareImport", "列 / 量"),
            QCoreApplication::translate("CompareImport", "目标组"), QCoreApplication::translate("CompareImport", "状态")
        });
        table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table_->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Stretch);
        table_->setColumnWidth(2, 122);
        table_->setColumnWidth(3, 47);
        table_->setColumnWidth(4, 126);
        table_->setColumnWidth(5, 155);
        table_->setColumnWidth(6, 178);
        table_->setMinimumHeight(131);
        table_->verticalHeader()->hide();
        layout->addWidget(table_);
        auto *actions = new QHBoxLayout;
        warning_ = ui::named(new QLabel(page), "ImportI0Warning");
        warning_->setWordWrap(true);
        actions->addWidget(warning_);
        actions->addStretch(1);
        confirm_ = ui::named(new QCheckBox(QCoreApplication::translate("CompareImport", "确认混用不同的列语义"), page), "ConfirmMixedQuantities");
        actions->addWidget(confirm_);
        apply_ = ui::named(new QPushButton(QCoreApplication::translate("CompareImport", "导入所选"), page), "ApplyImport");
        actions->addWidget(apply_);
        layout->addLayout(actions);
        setWidget(page);

        appendRows(std::move(entries));
        connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *) { validate(); });
        connect(confirm_, &QCheckBox::toggled, this, [this] { validate(); });
        connect(apply_, &QPushButton::clicked, this, [this] {
            QVector<ImportRow> selected;
            QStringList targets;
            for (int i = 0; i < entries_.size(); ++i) {
                if (!checked(i))
                    continue;
                auto entry = entries_[i];
                entry.name = table_->item(i, 0)->text().trimmed();
                entry.source.quantity = quantityFor(entry.column);
                entry.source.contentSha256 = states_[i].hash;
                selected.append(std::move(entry));
                targets.append(targetKey(i));
            }
            submit_(std::move(selected), std::move(targets));
        });
    }

    void appendRows(QVector<ImportRow> entries) {
        const QScopedValueRollback<bool> guard(updating_, true);
        confirm_->setChecked(false);
        const int first = int(entries_.size());
        entries_.append(std::move(entries));
        table_->setRowCount(int(entries_.size()));
        for (int index = first; index < entries_.size(); ++index) {
            const auto &entry = entries_[index];
            const bool spectrum = isSpectrum(entry);
            const bool selectable = entry.error.isEmpty() && entry.product != Product::Unknown;
            auto *name = item(index, 0, entry.name);
            name->setToolTip(entry.source.path);
            if (selectable) {
                name->setFlags(name->flags() | Qt::ItemIsUserCheckable | (spectrum ? Qt::ItemIsEditable : Qt::NoItemFlags));
                name->setCheckState(spectrum ? Qt::Checked : Qt::Unchecked);
            }
            item(index, 1, productLabel(entry.product));
            const auto edge = entry.source.edge.isEmpty() && !entry.edgeHint.isEmpty()
                ? QStringLiteral("≈ ") + entry.edgeHint : entry.source.edge;
            auto *badge = item(index, 2, spectrum ? QStringLiteral("%1 · %2").arg(edge.isEmpty() ? QStringLiteral("—") : edge,
                                                                                  metadataLabel(entry.source.level)) : QString{});
            if (spectrum) {
                badge->setData(Qt::UserRole, int(entry.source.level));
                badge->setData(Qt::AccessibleTextRole, badge->text());
                badge->setText({});
                badge->setToolTip(entry.source.level == MetadataLevel::Complete ? QStringLiteral("run.json") :
                                  entry.source.level == MetadataLevel::Partial ? QStringLiteral("spectrum_info.json") :
                                  QCoreApplication::translate("CompareImport", "由文件名和能量范围推断"));
                auto *sourceCell = new QWidget(table_);
                auto *sourceLayout = new QHBoxLayout(sourceCell);
                sourceLayout->setContentsMargins(4, 1, 4, 1);
                auto *edgeLabel = new QLabel(edge.isEmpty() ? QStringLiteral("—") : edge, sourceCell);
                auto *level = ui::named(new QLabel(metadataLabel(entry.source.level), sourceCell), "ImportMetadataBadge");
                level->setFrameShape(QFrame::StyledPanel);
                level->setMargin(2);
                level->setToolTip(badge->toolTip());
                level->setProperty("metadataLevel", int(entry.source.level));
                UiTheme::setTone(level, entry.source.level == MetadataLevel::Complete ? UiTheme::Tone::Ready :
                    entry.source.level == MetadataLevel::Partial ? UiTheme::Tone::Active : UiTheme::Tone::Warning);
                sourceLayout->addWidget(edgeLabel);
                sourceLayout->addWidget(level);
                sourceLayout->addStretch();
                table_->setCellWidget(index, 2, sourceCell);
            }
            item(index, 3, spectrum ? QString::number(entry.spectrum.energy.size()) : QString{});
            item(index, 4, entry.range() ? spanText(*entry.range()) : QString{});
            item(index, 7, {});
            if (spectrum) {
                auto *column = ui::named(new QComboBox(table_), "ImportColumn");
                column->addItems(entry.columns);
                column->setCurrentText(entry.column);
                column->setEnabled(selectable);
                table_->setCellWidget(index, 5, column);
                auto *targetCell = new QWidget(table_);
                auto *cellLayout = new QHBoxLayout(targetCell);
                cellLayout->setContentsMargins(0, 0, 0, 0);
                auto *target = ui::named(new QComboBox(targetCell), "ImportTarget");
                auto *newName = ui::named(new QLineEdit(targetCell), "ImportGroupName");
                newName->setPlaceholderText(QCoreApplication::translate("CompareImport", "组名"));
                newName->hide();
                cellLayout->addWidget(target);
                cellLayout->addWidget(newName);
                table_->setCellWidget(index, 6, targetCell);
                target->setEnabled(selectable);
                table_->setRowHeight(index, 30);
                auto &state = states_.emplace_back();
                state.column = column;
                state.target = target;
                state.newName = newName;
                state.hash = fingerprint(entry.spectrum, entry.column);
                connect(column, &QComboBox::currentTextChanged, this, [this, index](const QString &channel) {
                    auto &state = states_[index];
                    const auto &entry = entries_[index];
                    const auto previous = entries_[index].column;
                    state.hash = fingerprint(entry.spectrum, channel);
                    if (entry.product == Product::NearEdge) {
                        const auto oldDefault = nearName(entry, previous);
                        if (table_->item(index, 0)->text() == oldDefault)
                            table_->item(index, 0)->setText(nearName(entry, channel));
                    }
                    entries_[index].column = channel;
                    confirm_->setChecked(false);
                    validate(index);
                });
                connect(target, &QComboBox::currentIndexChanged, this, [this, index] {
                    if (updating_)
                        return;
                    auto &state = states_[index];
                    state.newName->setVisible(state.target->currentData().toString() == createGroup);
                state.hasTarget = true;
                    if (state.newName->isVisible())
                        state.newName->setFocus();
                    confirm_->setChecked(false);
                    validate();
                });
                connect(newName, &QLineEdit::textChanged, this, [this] { confirm_->setChecked(false); validate(); });
            } else {
                states_.emplace_back();
            }
        }
    }

    void setTargets(QVector<Target> current) {
        targets_ = std::move(current);
        {
            const QScopedValueRollback<bool> guard(updating_, true);
            for (int i = 0; i < entries_.size(); ++i) {
                auto &state = states_[i];
                if (!state.target)
                    continue;
                const auto &entry = entries_[i];
                const bool initialize = !state.hasTarget;
                auto selected = state.target->currentData().toString();
                state.target->clear();
                state.target->addItem(QCoreApplication::translate("CompareImport", "未归类"), unclassified);
                for (const auto &group : targets_)
                    if (group.id != unclassified)
                        state.target->addItem(group.name, group.id);
                if (entry.source.level != MetadataLevel::Inferred && !entry.source.edge.isEmpty()) {
                    const auto match = std::find_if(targets_.cbegin(), targets_.cend(), [&entry](const Target &group) {
                        return group.name == entry.source.edge;
                    });
                    const auto suggested = newPrefix + entry.source.edge;
                    if (match == targets_.cend())
                        state.target->addItem(entry.source.edge, suggested);
                    if (initialize) {
                        selected = match == targets_.cend() ? suggested : match->id;
                        if (match != targets_.cend() && match->window && entry.range() && !overlaps(*match->window, *entry.range())) {
                            selected = unclassified;
                            state.diverted = true;
                        }
                    }
                }
                if (entry.source.level == MetadataLevel::Inferred && !entry.edgeHint.isEmpty() &&
                    std::none_of(targets_.cbegin(), targets_.cend(), [&entry](const Target &group) { return group.name == entry.edgeHint; }))
                    state.target->addItem(QCoreApplication::translate("CompareImport", "确认 %1").arg(entry.edgeHint),
                                          newPrefix + entry.edgeHint);
                state.target->addItem(QCoreApplication::translate("CompareImport", "新建组…"), createGroup);
                state.target->setCurrentIndex(std::max(0, state.target->findData(selected)));
                state.newName->setVisible(state.target->currentData().toString() == createGroup);
                state.hasTarget = true;
            }
        }
        ready_ = true;
        validate();
    }

private:
    struct State {
        QComboBox *column = nullptr, *target = nullptr;
        QLineEdit *newName = nullptr;
        QByteArray hash;
        bool diverted = false, hasTarget = false, needsDuplicateDefault = true;
    };

    static bool isSpectrum(const ImportRow &entry) {
        return entry.product == Product::Stack || entry.product == Product::NearEdge;
    }

    static QString nearName(const ImportRow &entry, const QString &channel) {
        return QStringLiteral("%1 · %2 %3").arg(entry.sampleHint, entry.source.detectorGroup, quantityFor(channel)).trimmed();
    }

    QTableWidgetItem *item(int row, int column, const QString &label) {
        auto *cell = new QTableWidgetItem(label);
        cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        table_->setItem(row, column, cell);
        return cell;
    }

    bool checked(int row) const { return table_->item(row, 0)->checkState() == Qt::Checked; }

    QString targetKey(int row) const {
        const auto &state = states_[row];
        if (!state.target)
            return {};
        const auto id = state.target->currentData().toString();
        if (id == createGroup) {
            const auto name = state.newName->text().trimmed();
            return name.isEmpty() ? QString{} : newPrefix + name;
        }
        return id;
    }

    void validate(int changed = -1) {
        if (updating_ || !ready_)
            return;
        const QScopedValueRollback<bool> guard(updating_, true);
        QSet<QByteArray> known, seen;
        QHash<QString, QVector<SourceSnapshot>> sources;
        QHash<QString, Range> pendingWindows;
        QHash<QString, Range> targetWindows;
        for (const auto &target : targets_) {
            sources.insert(target.id, target.sources);
            if (target.window)
                targetWindows.insert(target.id, *target.window);
            for (const auto &source : target.sources)
                if (!source.contentSha256.isEmpty())
                    known.insert(source.contentSha256);
        }
        QVector<bool> duplicates(entries_.size());
        for (int i = 0; i < entries_.size(); ++i) {
            const auto &entry = entries_[i];
            const auto hash = states_[i].hash;
            if (!entry.error.isEmpty() || hash.isEmpty())
                continue;
            duplicates[i] = known.contains(hash) || seen.contains(hash);
            if (duplicates[i] && (states_[i].needsDuplicateDefault || changed == i))
                table_->item(i, 0)->setCheckState(Qt::Unchecked);
            states_[i].needsDuplicateDefault = false;
            seen.insert(hash);
        }
        bool incomplete = false;
        int selected = 0;
        for (int i = 0; i < entries_.size(); ++i) {
            if (!checked(i))
                continue;
            ++selected;
            const auto &entry = entries_[i];
            if (!isSpectrum(entry))
                continue;
            const auto target = targetKey(i);
            incomplete |= target.isEmpty() || table_->item(i, 0)->text().trimmed().isEmpty();
            auto source = entry.source;
            source.quantity = quantityFor(entry.column);
            sources[target].append(source);
            if (const auto range = entry.range()) {
                const auto previous = pendingWindows.constFind(target);
                const auto joint = previous == pendingWindows.cend() ? *range :
                    Range{std::max(range->low, previous->low), std::min(range->high, previous->high)};
                pendingWindows.insert(target, joint);
            }
        }
        QSet<QString> mixed, mixedSetting;
        for (auto it = sources.cbegin(); it != sources.cend(); ++it) {
            QSet<QString> quantities;
            for (const auto &source : it.value())
                if (!source.quantity.isEmpty())
                    quantities.insert(source.quantity);
            if (quantities.size() > 1)
                mixed.insert(it.key());
            if (mixedI0(it.value()))
                mixedSetting.insert(it.key());
        }

        bool needsConfirmation = false;
        bool hasI0Warning = false;
        for (int i = 0; i < entries_.size(); ++i) {
            const auto &entry = entries_[i];
            auto *cell = table_->item(i, 7);
            const auto target = targetKey(i);
            QStringList states;
            bool error = !entry.error.isEmpty();
            bool warning = false;
            if (error) {
                states.append(entry.error);
            } else if (entry.product == Product::Unknown) {
                states.append(QCoreApplication::translate("CompareImport", "未识别"));
            } else if (isSpectrum(entry)) {
                if (duplicates[i])
                    states.append(QCoreApplication::translate("CompareImport", "重复"));
                states.append(entry.source.level == MetadataLevel::Complete ? metadataLabel(entry.source.level)
                    : QCoreApplication::translate("CompareImport", "缺 run.json · legacy"));
                const auto range = entry.range();
                const auto destination = targetWindows.constFind(target);
                const auto joint = pendingWindows.constFind(target);
                if ((destination != targetWindows.cend() && range && !overlaps(*range, *destination)) ||
                    (joint != pendingWindows.cend() && !joint->valid()) || (target == unclassified && states_[i].diverted)) {
                    warning = true;
                    states.append(QCoreApplication::translate("CompareImport", "范围不相交"));
                }
                if (checked(i) && mixed.contains(target)) {
                    needsConfirmation = true;
                    error = true;
                    states.append(QCoreApplication::translate("CompareImport", "列语义混用"));
                }
                hasI0Warning |= checked(i) && mixedSetting.contains(target);
            }
            cell->setText(states.join(QStringLiteral(" · ")));
            cell->setToolTip(cell->text());
            cell->setForeground(error ? QBrush(QColor("#8c2330")) : warning ? QBrush(QColor("#674800")) : QBrush());
        }
        confirm_->setVisible(needsConfirmation);
        warning_->setText(hasI0Warning ? i0Warning() : QString{});
        warning_->setVisible(hasI0Warning);
        apply_->setEnabled(selected > 0 && !incomplete && (!needsConfirmation || confirm_->isChecked()));
    }

    QVector<ImportRow> entries_;
    QVector<State> states_;
    QVector<Target> targets_;
    QTableWidget *table_ = nullptr;
    QCheckBox *confirm_ = nullptr;
    QPushButton *apply_ = nullptr;
    QLabel *warning_ = nullptr;
    std::function<void(QVector<ImportRow>, QStringList)> submit_;
    bool ready_ = false, updating_ = false;
};

void ProjectWindow::closeImport() {
    if (auto *drawer = importDrawer_) {
        importDrawer_ = nullptr;
        drawer->close();
    }
}

void ProjectWindow::scanImport(const QStringList &paths) {
    working(true, tr("正在扫描导入产物…"));
    progress_->show();
    auto *watcher = new QFutureWatcher<QVector<ImportRow>>(this);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::progressRangeChanged, progress_, &QProgressBar::setRange);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::progressValueChanged, progress_, &QProgressBar::setValue);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::finished, this, [this, watcher] {
        auto rows = watcher->result();
        watcher->deleteLater();
        working(false);
        if (rows.isEmpty()) {
            feedback(tr("没有可列出的产物。"));
            return;
        }
        for (const auto &row : std::as_const(rows))
            if (!row.error.isEmpty())
                issues_.append({project_->activeGroup, {}, row.source.path, row.error});
        feedback({});
        if (importDrawer_) {
            importDrawer_->appendRows(std::move(rows));
            refreshImportTargets();
            controls();
            return;
        }
        auto *drawer = new ImportDrawer(std::move(rows), this,
            [this](QVector<ImportRow> entries, QStringList targets) {
                if (busy_)
                    return;
                closeImport();
                const bool hasAttachment = std::any_of(entries.cbegin(), entries.cend(),
                    [](const ImportRow &row) { return row.product == Product::Attachment; });
                if (!hasAttachment) {
                    applyImports(std::move(entries), targets);
                    return;
                }
                working(true, tr("正在计算附件指纹…"));
                auto *hash = new QFutureWatcher<QVector<ImportRow>>(this);
                connect(hash, &QFutureWatcher<QVector<ImportRow>>::finished, this, [this, hash, targets] {
                    auto ready = hash->result();
                    hash->deleteLater();
                    working(false);
                    applyImports(std::move(ready), targets);
                });
                hash->setFuture(QtConcurrent::run([entries = std::move(entries)]() mutable {
                    for (auto &entry : entries)
                        if (entry.product == Product::Attachment)
                            entry.source = sourceSnapshot(entry.source.path);
                    return entries;
                }));
            });
        drawer->setAttribute(Qt::WA_DeleteOnClose);
        importDrawer_ = drawer;
        connect(drawer, &QObject::destroyed, this, [this, drawer] {
            if (importDrawer_ == drawer)
                importDrawer_ = nullptr;
        });
        addDockWidget(Qt::BottomDockWidgetArea, drawer);
        refreshImportTargets();
        drawer->show();
        controls();
    });
    watcher->setFuture(QtConcurrent::run([paths](QPromise<QVector<ImportRow>> &promise) {
        promise.addResult(inspectImports(paths, [&promise](int value, int count) {
            if (value == 1)
                promise.setProgressRange(0, count);
            promise.setProgressValue(value);
        }));
    }));
}

void ProjectWindow::refreshImportTargets() {
    if (!importDrawer_)
        return;
    QVector<Target> targets;
    if (project_)
        for (const auto &entry : std::as_const(project_->groups)) {
            auto range = entry.autoWindow ? groupExtent(entry) : std::optional<Range>(entry.window);
            if (range && !range->valid())
                range = entry.window;
            Target target{entry.unclassified ? unclassified : entry.id, entry.name, range, {}};
            for (const auto &series : entry.series)
                if (series.source)
                    target.sources.append(*series.source);
            targets.append(std::move(target));
        }
    importDrawer_->setTargets(std::move(targets));
}

void ProjectWindow::applyImports(QVector<ImportRow> rows, const QStringList &targets) {
    if (!project_)
        return;
    auto before = snapshot();
    const auto previous = project_->activeGroup;
    QString firstGroup;
    int added = 0, attached = 0;
    for (int i = 0; i < rows.size(); ++i) {
        auto &row = rows[i];
        auto &source = row.source;
        if (row.product == Product::Attachment) {
            if (source.sha256.isEmpty()) {
                issues_.append({previous, {}, source.path, tr("无法读取附件。")});
            } else if (std::none_of(project_->attachments.cbegin(), project_->attachments.cend(),
                       [&source](const SourceSnapshot &entry) { return entry.sha256 == source.sha256 && entry.path == source.path; })) {
                project_->attachments.append(source);
                ++attached;
            }
            continue;
        }
        if (row.column.isEmpty() || !row.error.isEmpty())
            continue;
        const auto key = targets.value(i);
        QString targetName;
        if (key.startsWith(newPrefix))
            targetName = key.mid(newPrefix.size());
        else if (key == unclassified)
            targetName = tr("未归类");
        auto *destination = findGroup(key);
        if (key == unclassified || !targetName.isEmpty()) {
            for (auto &entry : project_->groups)
                if ((key == unclassified && entry.unclassified) ||
                    (key != unclassified && !entry.unclassified && entry.name == targetName)) {
                    destination = &entry;
                    break;
                }
            if (!destination) {
                destination = &project_->addGroup();
                destination->name = targetName;
                destination->unclassified = key == unclassified;
            }
        }
        if (!destination)
            continue;
        if (source.level == MetadataLevel::Inferred && key != unclassified && !row.edgeHint.isEmpty() &&
            destination->name.compare(row.edgeHint, Qt::CaseInsensitive) == 0) {
            source.edge = row.edgeHint;
            source.edgeConfirmed = true;
        }
        SpectrumSeries series;
        series.id = newId();
        series.sourcePath = source.path;
        series.channel = row.column;
        series.displayName = row.name;
        series.colorKey = RootStyle::color(destination->series.size()).name();
        series.available = true;
        series.source = source;
        const auto dataKey = series.dataKey();
        if (!files_.contains(dataKey))
            files_.insert(dataKey, row.spectrum);
        if (!project_->sourceCache.contains(dataKey))
            project_->sourceCache.insert(dataKey, row.spectrum);
        destination->series.append(std::move(series));
        if (firstGroup.isEmpty())
            firstGroup = destination->id;
        ++added;
    }
    project_->activeGroup = firstGroup.isEmpty() ? previous : firstGroup;
    if (project_->activeGroup != previous) {
        const QSignalBlocker block(groups_);
        for (int i = 0; i < groups_->count(); ++i)
            if (groups_->item(i)->data(Qt::UserRole).toString() == project_->activeGroup) {
                groups_->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
                break;
            }
    }
    if (added || attached) {
        groupWarnings_.clear();
        for (auto &entry : project_->groups)
            resolveWindow(entry);
        if (group() && !overview_)
            viewMode_ = int(group()->comparison.mode);
        commit(std::move(before));
    } else {
        controls();
    }
    feedback(tr("已导入 %1 条谱 · %2 个附件").arg(added).arg(attached));
}

void ProjectWindow::reloadSource() {
    const auto *active = group();
    if (!active || selected().size() != 1 || busy_)
        return;
    const auto id = selected().front();
    const auto existing = std::find_if(active->series.cbegin(), active->series.cend(),
        [&id](const SpectrumSeries &series) { return series.id == id; });
    if (existing == active->series.cend())
        return;
    const auto groupId = active->id;
    const auto series = *existing;
    const auto beforeHash = series.source ? series.source->sha256 : QByteArray{};
    const auto oldData = files_.value(series.dataKey());
    working(true, tr("正在检查来源文件…"));
    auto *watcher = new QFutureWatcher<QVector<ImportRow>>(this);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::finished, this, [this, watcher, series, groupId, beforeHash, oldData] {
        const auto rows = watcher->result();
        watcher->deleteLater();
        working(false);
        const auto ready = std::find_if(rows.cbegin(), rows.cend(), [&series](const ImportRow &row) {
            return row.error.isEmpty() && row.columns.contains(series.channel);
        });
        if (ready == rows.cend()) {
            const auto reason = !rows.isEmpty() && !rows.front().error.isEmpty() ? rows.front().error
                : tr("新文件中没有原来的通道。");
            feedback(reason, true);
            return;
        }
        if (ready->source.sha256 == beforeHash ||
            (beforeHash.isEmpty() && fingerprint(oldData, series.channel) == fingerprint(ready->spectrum, series.channel))) {
            feedback(tr("来源内容一致。"));
            return;
        }

        auto *prompt = new QMenu(this);
        prompt->setObjectName("ReloadSourceMenu");
        prompt->setAttribute(Qt::WA_DeleteOnClose);
        auto *notice = prompt->addAction(tr("来源文件的 SHA256 已变化"));
        notice->setEnabled(false);
        auto *refresh = prompt->addAction(tr("刷新数据"));
        refresh->setObjectName("RefreshSourceData");
        auto *keep = prompt->addAction(tr("保留旧数据"));
        keep->setObjectName("KeepSourceData");
        connect(keep, &QAction::triggered, this, [this] { feedback(tr("已保留旧数据。")); });
        connect(refresh, &QAction::triggered, this, [this, row = *ready, series, groupId] {
            if (!findGroup(groupId))
                return;
            auto before = snapshot();
            auto *target = findGroup(groupId);
            auto it = std::find_if(target->series.begin(), target->series.end(), [&series](const SpectrumSeries &entry) {
                return entry.id == series.id && entry.channel == series.channel;
            });
            if (it == target->series.end())
                return;
            it->source = row.source;
            it->source->quantity = quantityFor(it->channel);
            it->source->contentSha256 = fingerprint(row.spectrum, it->channel);
            if (series.source && series.source->edgeConfirmed && it->source->edge.isEmpty()) {
                it->source->edge = series.source->edge;
                it->source->edgeConfirmed = true;
            }
            it->sourcePath = row.source.path;
            const auto key = it->dataKey();
            project_->sourceCache.insert(key, row.spectrum);
            files_.insert(key, row.spectrum);
            resolveWindow(*target);
            groupWarnings_.remove(groupId);
            commit(std::move(before));
            feedback(tr("来源数据已刷新。"));
        });
        prompt->popup(reloadSource_->mapToGlobal(QPoint(0, reloadSource_->height())));
    });
    watcher->setFuture(QtConcurrent::run([path = series.sourcePath] { return inspectImports({path}); }));
}
} // namespace compare
