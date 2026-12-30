#include "ProjectWindow.h"
#include <QStackedWidget>
#include "ProjectWindowUi.h"
#include "RootStyle.h"
#include "UiTheme.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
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
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>
#include <QtConcurrentRun>
#include <algorithm>
#include <cmath>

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
    case Product::Stack: return QCoreApplication::translate("CompareImport", "总谱");
    case Product::Module: return QCoreApplication::translate("CompareImport", "模组");
    case Product::Crystal: return QCoreApplication::translate("CompareImport", "晶体");
    case Product::NearEdge: return QCoreApplication::translate("CompareImport", "近边表");
    case Product::External: return QCoreApplication::translate("CompareImport", "外部表");
    case Product::Attachment: return QCoreApplication::translate("CompareImport", "附件");
    case Product::Unknown: return QCoreApplication::translate("CompareImport", "未识别");
    }
    return {};
}

QString sourceGroup(const ImportRow &entry) {
    const QFileInfo file(entry.source.path);
    const auto name = file.fileName();
    const bool result = name.compare("spectrum_data.txt", Qt::CaseInsensitive) == 0 ||
                        name.compare("spectrum_all_data.txt", Qt::CaseInsensitive) == 0 ||
                        (entry.product == Product::Crystal && name.endsWith("_data.txt", Qt::CaseInsensitive));
    return result && !file.dir().dirName().isEmpty() ? file.dir().dirName() : file.completeBaseName();
}

struct Target {
    QString id, name;
    std::optional<Range> window;
    QVector<SourceSnapshot> sources;
};
}

class ImportDrawer final : public QDockWidget {
public:
    ImportDrawer(QVector<ImportRow> entries, ProjectWindow *owner, bool embedded,
                 std::function<void(QVector<ImportRow>, QStringList)> submit)
        : QDockWidget(QCoreApplication::translate("CompareImport", "导入清单"), owner),
          embedded_(embedded), submit_(std::move(submit)) {
        setObjectName("ImportDrawer");
        setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
        setFeatures(QDockWidget::DockWidgetClosable);
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(6, 3, 6, 5);
        layout->setSpacing(4);
        setupFilters(page, layout);
        table_ = ui::named(new QTableWidget(0, 9, page), "ImportTable");
        table_->setHorizontalHeaderLabels(
            {QCoreApplication::translate("CompareImport", "名称"),
             QCoreApplication::translate("CompareImport", "类型"),
             QCoreApplication::translate("CompareImport", "能区 / 来源"),
             QCoreApplication::translate("CompareImport", "点数"),
             QCoreApplication::translate("CompareImport", "能量范围"),
             QCoreApplication::translate("CompareImport", "列 / 量"),
             embedded_ ? QCoreApplication::translate("CompareImport", "目标能区")
                       : QCoreApplication::translate("CompareImport", "目标组"),
             QCoreApplication::translate("CompareImport", "状态"), QStringLiteral("q (Å⁻¹)")});
        table_->horizontalHeader()->moveSection(8, 5);
        table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table_->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Stretch);
        table_->setColumnWidth(1, 65);
        table_->setColumnWidth(2, 124);
        table_->setColumnWidth(3, 47);
        table_->setColumnWidth(4, 126);
        table_->setColumnWidth(5, 110);
        table_->setColumnWidth(6, 146);
        table_->setColumnWidth(8, 78);
        table_->setMinimumHeight(131);
        table_->verticalHeader()->hide();
        layout->addWidget(table_);
        auto *actions = new QHBoxLayout;
        setupActions(page, actions);
        apply_ = ui::named(new QPushButton(QCoreApplication::translate("CompareImport", "导入所选"), page), "ApplyImport");
        UiTheme::setTone(apply_, UiTheme::Tone::Ready);
        actions->addWidget(apply_);
        layout->addLayout(actions);
        auto *messages = new QHBoxLayout;
        warning_ = ui::named(new QLabel(page), "ImportI0Warning");
        warning_->setWordWrap(true);
        messages->addWidget(warning_, 1);
        confirm_ = ui::named(new QCheckBox(QCoreApplication::translate("CompareImport", "确认混用不同的列语义"), page), "ConfirmMixedQuantities");
        messages->addWidget(confirm_);
        layout->addLayout(messages);
        setWidget(page);

        appendRows(std::move(entries));
        connect(table_, &QTableWidget::currentCellChanged, this, [this] { updatePreview(); });
        connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
            if (updating_ || item->column() != 0)
                return;
            if (isSpectrum(entries_[item->row()])) {
                const QSignalBlocker block(confirm_);
                confirm_->setChecked(false);
            }
            validate();
        });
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

    std::function<void(const ImportRow *, const QString &)> preview;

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
                name->setCheckState(spectrum && entry.defaultChecked ? Qt::Checked : Qt::Unchecked);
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
            auto *momentum = item(index, 8, {});
            if (entry.source.q) {
                momentum->setText(QString::number(*entry.source.q, 'g', 5));
                momentum->setData(Qt::UserRole, *entry.source.q);
                auto label = QStringLiteral("q = %1 Å⁻¹").arg(*entry.source.q, 0, 'g', 10);
                if (entry.source.dq)
                    label += QStringLiteral("\nΔq = %1 Å⁻¹").arg(*entry.source.dq, 0, 'g', 10);
                momentum->setToolTip(label);
            }
            if (spectrum) {
                auto *column = ui::named(new QComboBox(table_), "ImportColumn");
                column->addItems(entry.columns);
                column->setCurrentText(entry.column);
                column->setEnabled(selectable && column->count() > 1);
                column->setToolTip(entry.column);
                table_->setCellWidget(index, 5, column);
                auto *targetCell = new QWidget(table_);
                auto *cellLayout = new QHBoxLayout(targetCell);
                cellLayout->setContentsMargins(0, 0, 0, 0);
                auto *target = ui::named(new QComboBox(targetCell), "ImportTarget");
                target->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                auto *newName = ui::named(new QLineEdit(targetCell), "ImportGroupName");
                newName->setPlaceholderText(embedded_
                                                ? QCoreApplication::translate("CompareImport", "能区名称")
                                                : QCoreApplication::translate("CompareImport", "组名"));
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
                    if (updating_)
                        return;
                    {
                        const QScopedValueRollback<bool> guard(updating_, true);
                        auto &state = states_[index];
                        auto &entry = entries_[index];
                        const bool autoLabel = table_->item(index, 0)->text() == entry.name;
                        selectImportChannel(entry, channel);
                        state.hash = fingerprint(entry.spectrum, channel);
                        state.column->setToolTip(channel);
                        if (autoLabel)
                            table_->item(index, 0)->setText(entry.name);
                        confirm_->setChecked(false);
                        updateModules();
                    }
                    validate(index);
                });
                connect(target, &QComboBox::currentIndexChanged, this, [this, index] {
                    if (updating_)
                        return;
                    auto &state = states_[index];
                    state.newName->setVisible(state.target->currentData().toString() == createGroup);
                    state.hasTarget = true;
                    state.target->setToolTip(state.target->currentText());
                    if (state.newName->isVisible())
                        state.newName->setFocus();
                    const QSignalBlocker block(confirm_);
                    confirm_->setChecked(false);
                    validate();
                });
                connect(newName, &QLineEdit::textChanged, this, [this] {
                    const QSignalBlocker block(confirm_);
                    confirm_->setChecked(false);
                    validate();
                });
            } else {
                states_.emplace_back();
            }
        }
        updateModules();
        if (first == 0 && std::none_of(entries_.cbegin(), entries_.cend(), [](const ImportRow &entry) {
                return isSpectrum(entry) && entry.error.isEmpty();
            }))
            type_->setCurrentIndex(type_->findData("all"));
    }

    void useCurrentTarget() { assignTargets("@current"); }

    void setTargets(QVector<Target> current, const QString &active) {
        targets_ = std::move(current);
        active_ = active;
        {
            const QScopedValueRollback<bool> guard(updating_, true);
            const auto batchKey = batchTarget_->currentData();
            batchTarget_->clear();
            batchTarget_->addItem(embedded_ ? QCoreApplication::translate("CompareImport", "当前能区")
                                            : QCoreApplication::translate("CompareImport", "当前组"),
                                  "@current");
            batchTarget_->addItem(embedded_ ? QCoreApplication::translate("CompareImport", "按模组拆分")
                                            : QCoreApplication::translate("CompareImport", "按模组分组"),
                                  "@module");
            batchTarget_->addItem(embedded_
                                      ? QCoreApplication::translate("CompareImport", "按通道 / 晶体拆分")
                                      : QCoreApplication::translate("CompareImport", "按通道 / 晶体分组"),
                                  "@channel");
            batchTarget_->addItem(embedded_ ? QCoreApplication::translate("CompareImport", "按来源结果拆分")
                                            : QCoreApplication::translate("CompareImport", "按来源结果分组"),
                                  "@source");
            targetNames_.clear();
            for (const auto &group : targets_) {
                batchTarget_->addItem(group.name, group.id);
                if (group.id != unclassified && !targetNames_.contains(group.name))
                    targetNames_.insert(group.name, group.id);
            }
            batchTarget_->setCurrentIndex(std::max(0, batchTarget_->findData(batchKey)));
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
                if (entry.source.edge.isEmpty() && !entry.edgeHint.isEmpty() && !targetNames_.contains(entry.edgeHint))
                    state.target->addItem(QCoreApplication::translate("CompareImport", "确认 %1").arg(entry.edgeHint),
                                          newPrefix + entry.edgeHint);
                if (selected.startsWith(newPrefix)) {
                    const auto name = selected.mid(newPrefix.size());
                    selected = targetNames_.value(name, selected);
                    if (state.target->findData(selected) < 0)
                        state.target->addItem(name, selected);
                }
                state.target->addItem(embedded_ ? QCoreApplication::translate("CompareImport", "新建能区…")
                                                : QCoreApplication::translate("CompareImport", "新建组…"),
                                      createGroup);
                state.target->setCurrentIndex(std::max(0, state.target->findData(selected)));
                state.target->setToolTip(state.target->currentText());
                state.newName->setVisible(state.target->currentData().toString() == createGroup);
                state.hasTarget = true;
            }
        }
        ready_ = true;
        validate();
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        QDockWidget::closeEvent(event);
        if (event->isAccepted() && preview)
            preview(nullptr, {});
    }

private:
    struct State {
        QComboBox *column = nullptr, *target = nullptr;
        QLineEdit *newName = nullptr;
        QByteArray hash;
        bool diverted = false, hasTarget = false, needsDuplicateDefault = true;
    };

    static bool isSpectrum(const ImportRow &entry) {
        return entry.product == Product::Stack || entry.product == Product::NearEdge || entry.product == Product::External ||
               entry.product == Product::Module || entry.product == Product::Crystal;
    }

    static QString moduleOf(const ImportRow &entry) {
        return entry.source.module.isEmpty() ? entry.source.detectorGroup : entry.source.module;
    }

    void setupFilters(QWidget *page, QVBoxLayout *layout) {
        auto *filters = new QHBoxLayout;
        type_ = ui::named(new QComboBox(page), "ImportTypeFilter");
        type_->addItem(QCoreApplication::translate("CompareImport", "有效谱"), "spectra");
        type_->addItem(productLabel(Product::Stack), "stack");
        type_->addItem(productLabel(Product::Module), "module");
        type_->addItem(productLabel(Product::Crystal), "crystal");
        type_->addItem(productLabel(Product::NearEdge), "near");
        type_->addItem(productLabel(Product::External), "external");
        type_->addItem(QCoreApplication::translate("CompareImport", "其他"), "other");
        type_->addItem(QCoreApplication::translate("CompareImport", "全部"), "all");
        module_ = ui::named(new QComboBox(page), "ImportModuleFilter");
        search_ = ui::named(new QLineEdit(page), "ImportSearch");
        search_->setPlaceholderText(QCoreApplication::translate("CompareImport", "搜索名称、列名或路径"));
        search_->setClearButtonEnabled(true);
        filters->addWidget(type_);
        filters->addWidget(module_);
        filters->addWidget(search_, 1);
        filters->addWidget(new QLabel(QStringLiteral("q (Å⁻¹)"), page));
        qMin_ = ui::named(new QLineEdit(page), "ImportQMin");
        qMax_ = ui::named(new QLineEdit(page), "ImportQMax");
        qMin_->setPlaceholderText(QCoreApplication::translate("CompareImport", "下限"));
        qMax_->setPlaceholderText(QCoreApplication::translate("CompareImport", "上限"));
        for (auto *field : {qMin_, qMax_}) {
            field->setMaximumWidth(90);
            field->setClearButtonEnabled(true);
            filters->addWidget(field);
        }
        auto *reset = ui::named(new QPushButton(QCoreApplication::translate("CompareImport", "重置筛选"), page),
                                "ImportResetFilter");
        filters->addWidget(reset);
        standard_ =
            ui::named(new QPushButton(embedded_ ? QCoreApplication::translate("CompareImport", "整套选择")
                                                : QCoreApplication::translate("CompareImport", "标准分组"),
                                      page),
                      "ImportStandardGroups");
        standard_->setToolTip(
            embedded_ ? QCoreApplication::translate(
                            "CompareImport",
                            "重置筛选并勾选有效谱。总谱和模组谱放入当前能区，晶体谱按所属模组拆分。")
                      : QCoreApplication::translate(
                            "CompareImport",
                            "重置筛选并选中整套有效谱。总谱和模组谱放入当前组，晶体按所属模组分组。"));
        filters->addWidget(standard_);
        layout->addLayout(filters);
        for (auto *combo : {type_, module_})
            connect(combo, &QComboBox::currentIndexChanged, this, [this] { filterRows(); });
        for (auto *field : {search_, qMin_, qMax_})
            connect(field, &QLineEdit::textChanged, this, [this] { filterRows(); });
        connect(reset, &QPushButton::clicked, this, &ImportDrawer::resetFilters);
        connect(standard_, &QPushButton::clicked, this, [this] {
            resetFilters();
            selectRows(Selection::Only);
            assignTargets("@standard");
            table_->setCurrentCell(-1, -1);
            table_->scrollToTop();
        });
    }

    void resetFilters() {
        {
            const QScopedValueRollback<bool> guard(updating_, true);
            type_->setCurrentIndex(0);
            module_->setCurrentIndex(0);
            search_->clear();
            qMin_->clear();
            qMax_->clear();
        }
        filterRows();
    }

    bool isStandardResult() const {
        QString directory;
        QSet<QString> crystals;
        bool total = false, modules = false;
        for (const auto &entry : entries_) {
            if (!isSpectrum(entry) || !entry.error.isEmpty())
                continue;
            const QFileInfo file(entry.source.path);
            if (directory.isEmpty())
                directory = file.absolutePath();
            if (directory != file.absolutePath() || entry.product == Product::NearEdge || entry.product == Product::External)
                return false;
            if (entry.product == Product::Stack) {
                if (total || file.fileName().compare("spectrum_data.txt", Qt::CaseInsensitive) ||
                    entry.column != entry.spectrum.defaultChannel)
                    return false;
                total = true;
            } else if (entry.product == Product::Module) {
                modules = true;
            } else if (entry.product == Product::Crystal) {
                if (entry.source.module.isEmpty() || crystals.contains(entry.source.crystal))
                    return false;
                crystals.insert(entry.source.crystal);
            }
        }
        return total && modules && !crystals.isEmpty();
    }

    enum class Selection { Only, Add, Clear };

    void setupActions(QWidget *page, QHBoxLayout *actions) {
        auto button = [this, page, actions](const char *id, const QString &label, Selection mode) {
            auto *action = ui::named(new QPushButton(label, page), id);
            actions->addWidget(action);
            connect(action, &QPushButton::clicked, this, [this, mode] { selectRows(mode); });
            return action;
        };
        only_ = button("ImportSelectOnly", QCoreApplication::translate("CompareImport", "只选筛选结果"), Selection::Only);
        more_ = button("ImportSelectMore", QCoreApplication::translate("CompareImport", "加选"), Selection::Add);
        clear_ = button("ImportClear", QCoreApplication::translate("CompareImport", "清空"), Selection::Clear);
        const auto tip = QCoreApplication::translate("CompareImport", "仅批量勾选有效谱，跳过重复数据。附件可单独勾选。");
        only_->setToolTip(tip);
        more_->setToolTip(tip);
        summary_ = ui::named(new QLabel(page), "ImportSelectionSummary");
        actions->addWidget(summary_, 1);
        batchTarget_ = ui::named(new QComboBox(page), "ImportBatchTarget");
        batchTarget_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        batchTarget_->setMinimumContentsLength(11);
        actions->addWidget(batchTarget_);
        assign_ = ui::named(new QPushButton(QCoreApplication::translate("CompareImport", "分配所选"), page), "ImportAssignTarget");
        assign_->setToolTip(
            embedded_ ? QCoreApplication::translate("CompareImport",
                                                    "为所有已勾选的谱设置目标能区，包括被筛选隐藏的谱。")
                      : QCoreApplication::translate("CompareImport",
                                                    "为所有已勾选的谱设置目标组，包括被筛选隐藏的谱。"));
        actions->addWidget(assign_);
        connect(assign_, &QPushButton::clicked, this, [this] { assignTargets(batchTarget_->currentData().toString()); });
    }

    void updateModules() {
        const auto selected = module_->currentData();
        QSet<QString> modules;
        for (const auto &entry : std::as_const(entries_)) {
            const auto module = moduleOf(entry);
            if (!module.isEmpty())
                modules.insert(module);
        }
        auto names = modules.values();
        std::sort(names.begin(), names.end());
        module_->clear();
        module_->addItem(QCoreApplication::translate("CompareImport", "所有模组"), QString{});
        for (const auto &name : names)
            module_->addItem(name, name);
        module_->setCurrentIndex(std::max(0, module_->findData(selected)));
        standard_->setVisible(isStandardResult());
    }

    void filterRows() {
        if (!ready_ || updating_)
            return;
        const auto kind = type_->currentData().toString();
        const auto module = module_->currentData().toString();
        const auto keyword = search_->text().trimmed();
        bool valid = true;
        const auto parse = [&valid](const QLineEdit *field) -> std::optional<double> {
            const auto input = field->text().trimmed();
            if (input.isEmpty())
                return {};
            bool ok = false;
            const auto value = input.toDouble(&ok);
            valid &= ok && std::isfinite(value) && value >= 0;
            return value;
        };
        const auto low = parse(qMin_), high = parse(qMax_);
        valid &= !low || !high || *low <= *high;
        int visible = 0, selected = 0, hidden = 0, candidates = 0, spectra = 0;
        for (int i = 0; i < entries_.size(); ++i) {
            const auto &entry = entries_[i];
            const auto &src = entry.source;
            const bool usable = isSpectrum(entry) && entry.error.isEmpty();
            const bool match = valid && (kind == "all" || (kind == "spectra" && usable) ||
                (kind == "stack" && entry.product == Product::Stack) ||
                (kind == "module" && entry.product == Product::Module) ||
                (kind == "crystal" && entry.product == Product::Crystal) ||
                (kind == "near" && entry.product == Product::NearEdge) ||
                (kind == "external" && entry.product == Product::External) ||
                (kind == "other" && !usable)) &&
                (module.isEmpty() || module == moduleOf(entry)) &&
                (!low || (src.q && *src.q >= *low)) && (!high || (src.q && *src.q <= *high)) &&
                (keyword.isEmpty() || table_->item(i, 0)->text().contains(keyword, Qt::CaseInsensitive) ||
                 entry.column.contains(keyword, Qt::CaseInsensitive) || src.path.contains(keyword, Qt::CaseInsensitive));
            if (table_->isRowHidden(i) == match)
                table_->setRowHidden(i, !match);
            visible += match;
            candidates += match && usable;
            if (checked(i)) {
                ++selected;
                hidden += !match;
                spectra += usable;
            }
        }
        summary_->setProperty("visibleCount", visible);
        summary_->setProperty("selectedCount", selected);
        summary_->setProperty("hiddenSelectedCount", hidden);
        auto text = valid ? QCoreApplication::translate("CompareImport", "可见 %1/%2 · 已选 %3").arg(visible).arg(entries_.size()).arg(selected)
                          : QCoreApplication::translate("CompareImport", "q 范围无效");
        if (hidden)
            text += QCoreApplication::translate("CompareImport", "（隐藏 %1）").arg(hidden);
        summary_->setText(text);
        only_->setEnabled(candidates > 0);
        more_->setEnabled(candidates > 0);
        clear_->setEnabled(selected > 0);
        assign_->setEnabled(valid && spectra > 0);
        apply_->setEnabled(valid && canImport_);
        updatePreview();
    }

    void updatePreview() {
        if (!preview || !ready_ || updating_)
            return;
        const auto usable = [this](int index) {
            return index >= 0 && index < entries_.size() && !table_->isRowHidden(index) &&
                   isSpectrum(entries_[index]) && entries_[index].error.isEmpty();
        };
        int row = table_->currentRow();
        if (!usable(row)) {
            row = 0;
            while (row < entries_.size() && !usable(row))
                ++row;
        }
        if (usable(row))
            preview(&entries_[row], table_->item(row, 0)->text());
        else
            preview(nullptr, {});
    }

    void selectRows(Selection mode) {
        {
            const QScopedValueRollback<bool> guard(updating_, true);
            confirm_->setChecked(false);
            auto used = projectHashes_;
            if (mode == Selection::Add)
                for (int i = 0; i < entries_.size(); ++i)
                    if (checked(i))
                        used.insert(states_[i].hash);
            for (int i = 0; i < entries_.size(); ++i) {
                auto *cell = table_->item(i, 0);
                if (!(cell->flags() & Qt::ItemIsUserCheckable) || (checked(i) && mode == Selection::Add))
                    continue;
                const auto &hash = states_[i].hash;
                const bool select = mode != Selection::Clear && !table_->isRowHidden(i) &&
                                    isSpectrum(entries_[i]) && !hash.isEmpty() && !used.contains(hash);
                if (select)
                    used.insert(hash);
                cell->setCheckState(select ? Qt::Checked : Qt::Unchecked);
            }
        }
        validate();
    }

    void assignTargets(const QString &strategy) {
        {
            const QScopedValueRollback<bool> guard(updating_, true);
            confirm_->setChecked(false);
            for (int i = 0; i < entries_.size(); ++i) {
                auto &state = states_[i];
                if (!checked(i) || !state.target)
                    continue;
                const auto &entry = entries_[i];
                const auto action = strategy == "@standard"
                    ? (entry.product == Product::Crystal ? QStringLiteral("@module") : QStringLiteral("@current"))
                    : strategy;
                QString key = action == "@current" ? active_ : action;
                if (action == "@module" || action == "@channel" || action == "@source") {
                    auto name = action == "@module" ? moduleOf(entry) :
                                action == "@channel" ? entry.source.crystal : sourceGroup(entry);
                    if (name.isEmpty())
                        name = entry.column;
                    key = targetNames_.value(name, newPrefix + name);
                    if (state.target->findData(key) < 0)
                        state.target->insertItem(state.target->count() - 1, name, key);
                }
                state.target->setCurrentIndex(std::max(0, state.target->findData(key)));
                state.target->setToolTip(state.target->currentText());
                state.newName->hide();
                state.diverted = false;
            }
        }
        validate();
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
            return name.isEmpty() ? QString{} : targetNames_.value(name, newPrefix + name);
        }
        return id;
    }

    void validate(int changed = -1) {
        if (updating_ || !ready_)
            return;
        validateRows(changed);
        filterRows();
    }

    void validateRows(int changed) {
        const QScopedValueRollback<bool> guard(updating_, true);
        projectHashes_.clear();
        QHash<QString, QVector<SourceSnapshot>> sources;
        QHash<QString, Range> pendingWindows;
        QHash<QString, Range> targetWindows;
        for (const auto &target : targets_) {
            sources.insert(target.id, target.sources);
            if (target.window)
                targetWindows.insert(target.id, *target.window);
            for (const auto &source : target.sources)
                if (!source.contentSha256.isEmpty())
                    projectHashes_.insert(source.contentSha256);
        }
        // Preserve explicit choices. An unselected total can equal a one-module spectrum.
        auto occupied = projectHashes_;
        for (int i = 0; i < entries_.size(); ++i)
            if (checked(i) && i != changed && !states_[i].needsDuplicateDefault)
                occupied.insert(states_[i].hash);
        for (int i = 0; i < entries_.size(); ++i) {
            auto &state = states_[i];
            if (!state.needsDuplicateDefault && i != changed)
                continue;
            state.needsDuplicateDefault = false;
            if (!checked(i) || state.hash.isEmpty())
                continue;
            if (occupied.contains(state.hash))
                table_->item(i, 0)->setCheckState(Qt::Unchecked);
            else
                occupied.insert(state.hash);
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
        auto seen = projectHashes_;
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
                const auto &hash = states_[i].hash;
                if (seen.contains(hash) || (!checked(i) && occupied.contains(hash)))
                    states.append(QCoreApplication::translate("CompareImport", "重复"));
                if (checked(i))
                    seen.insert(hash);
                states.append(entry.spectrum.warnings);
                const auto conflict = sourceWarning(entry.source);
                if (!conflict.isEmpty())
                    states.append(conflict);
                warning = !entry.spectrum.warnings.isEmpty() || !conflict.isEmpty();
                if (states.isEmpty()) {
                    if (!entry.source.scans.isEmpty())
                        states.append(QCoreApplication::translate("CompareImport", "扫描 %1").arg(entry.source.scans.join(", ")));
                    else
                        states.append(QFileInfo(entry.source.path).fileName());
                }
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
        canImport_ = selected > 0 && !incomplete && (!needsConfirmation || confirm_->isChecked());
    }

    QVector<ImportRow> entries_;
    QVector<State> states_;
    QVector<Target> targets_;
    QString active_;
    QHash<QString, QString> targetNames_;
    QSet<QByteArray> projectHashes_;
    QTableWidget *table_ = nullptr;
    QComboBox *type_ = nullptr, *module_ = nullptr, *batchTarget_ = nullptr;
    QLineEdit *search_ = nullptr, *qMin_ = nullptr, *qMax_ = nullptr;
    QCheckBox *confirm_ = nullptr;
    QPushButton *only_ = nullptr, *more_ = nullptr, *clear_ = nullptr, *assign_ = nullptr;
    QPushButton *apply_ = nullptr, *standard_ = nullptr;
    QLabel *warning_ = nullptr, *summary_ = nullptr;
    const bool embedded_;
    std::function<void(QVector<ImportRow>, QStringList)> submit_;
    bool ready_ = false, updating_ = false, canImport_ = false;
};

void ProjectWindow::closeImport() {
    if (auto *drawer = importDrawer_) {
        importDrawer_ = nullptr;
        previewImport(nullptr);
        drawer->close();
    }
}

void ProjectWindow::showSampleBrowser(bool visible) {
    if (!embedded_ || busy_ || (!visible && !project_))
        return;
    if (importDrawer_)
        importDrawer_->setVisible(!visible);
    pages_->setCurrentIndex(visible ? 0 : 1);
}

void ProjectWindow::scanImport(const QStringList &paths, const QHash<QString, QString> &sampleLabels,
                               const QHash<QString, QString> &projectPaths) {
    working(true, tr("正在扫描导入产物…"));
    progress_->show();
    auto *watcher = new QFutureWatcher<QVector<ImportRow>>(this);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::progressRangeChanged, progress_, &QProgressBar::setRange);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::progressValueChanged, progress_, &QProgressBar::setValue);
    connect(watcher, &QFutureWatcher<QVector<ImportRow>>::finished, this, [this, watcher, sampleLabels, projectPaths] {
        auto rows = watcher->result();
        watcher->deleteLater();
        working(false);
        if (rows.isEmpty()) {
            feedback(tr("没有可列出的产物。"));
            return;
        }
        // Use the current sample label in the legend, leaving the scientific
        // source metadata and its fingerprint untouched.
        QSet<QString> knownEdges;
        bool missingEdge = false;
        std::optional<Range> common;
        for (auto &row : rows) {
            const auto label = sampleLabels.value(row.source.path);
            const auto internal = projectPaths.value(row.source.path);
            if (!internal.isEmpty())
                row.source.path = internal;
            if (!row.error.isEmpty())
                continue;
            if (!label.isEmpty()) {
                if (row.source.inProject())
                    row.name = label;
                else if (!row.sampleHint.isEmpty() && row.name.startsWith(row.sampleHint))
                    row.name.replace(0, row.sampleHint.size(), label);
                else
                    row.name = label + " · " + row.name;
                row.sampleHint = label;
            }
            if (row.defaultChecked && row.range()) {
                if (row.source.edge.isEmpty())
                    missingEdge = true;
                else
                    knownEdges.insert(row.source.edge);
                const auto range = *row.range();
                common = common ? Range{std::max(common->low, range.low), std::min(common->high, range.high)} : range;
            }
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
        auto *drawer = new ImportDrawer(std::move(rows), this, embedded_,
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
        drawer->preview = [this, drawer](const ImportRow *row, const QString &name) {
            if (importDrawer_ == drawer)
                previewImport(row, name);
        };
        connect(drawer, &QObject::destroyed, this, [this, drawer] {
            if (importDrawer_ == drawer)
                importDrawer_ = nullptr;
        });
        addDockWidget(Qt::BottomDockWidgetArea, drawer);
        refreshImportTargets();
        // The sample browser can mix annotated and unannotated sources.
        // A calculation may have a relative energy axis. Let the user align it
        // in the current group without assigning an unconfirmed chemical edge.
        if (embedded_ && missingEdge && knownEdges.size() <= 1 && common && group() && !group()->unclassified &&
            (common->valid() || group()->series.isEmpty() || knownEdges.size() == 1))
            drawer->useCurrentTarget();
        drawer->show();
        controls();
    });
    watcher->setFuture(QtConcurrent::run([paths, reader = nativeReader_](QPromise<QVector<ImportRow>> &promise) {
        promise.addResult(inspectImports(paths, [&promise](int value, int count) {
            if (value == 1)
                promise.setProgressRange(0, count);
            promise.setProgressValue(value);
        }, reader));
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
    const auto *active = group();
    importDrawer_->setTargets(std::move(targets), !active || active->unclassified ? unclassified : active->id);
}

QString ProjectWindow::addProjectSpectrum(const QString &name, const QVector<double> &energyEv,
                                         const QVector<double> &intensity, const QString &description,
                                         bool energyLoss, std::optional<double> meanQ) {
    if (!embedded_ || busy_)
        return tr("数据比较正在处理其他任务，请稍后重试。");
    if (name.trimmed().isEmpty() || energyEv.size() < 2 || intensity.size() != energyEv.size() ||
        !Range{energyEv.first(), energyEv.last()}.valid())
        return tr("没有可加入比较的有效谱线。");
    for (qsizetype i = 0; i < energyEv.size(); ++i)
        if (!std::isfinite(energyEv[i]) || !std::isfinite(intensity[i]) || (i && energyEv[i] <= energyEv[i - 1]))
            return tr("谱线包含无效数值或能量未严格递增。");
    ImportRow row;
    row.name = name.trimmed();
    row.column = QStringLiteral("Intensity");
    auto &spectrum = row.spectrum;
    spectrum.channels = {row.column};
    spectrum.defaultChannel = row.column;
    spectrum.energy = energyEv;
    spectrum.values = {intensity};
    spectrum.step = SpectrumFile::medianStep(energyEv);
    auto &source = row.source;
    source.description = description;
    source.q = meanQ;
    source.external = !energyLoss;
    source.modified = QDateTime::currentDateTimeUtc();
    source.size = qint64(energyEv.size()) * 2 * sizeof(double);
    source.sha256 = source.contentSha256 = fingerprint(spectrum, row.column);
    source.path = projectSpectrumPrefix + QString::fromLatin1(source.sha256);
    source.level = MetadataLevel::Partial;
    if (!project_)
        startProject();
    if (!group())
        addGroup();
    const auto *active = group();
    if (!active)
        return tr("无法打开当前比较能区。");
    auto target = active->id;
    // Do not clip an existing comparison or silently shift the incoming energy axis.
    const auto window = active->window;
    const bool hadHorizontalRange = active->plot.xRange.has_value();
    const bool separate = !active->series.isEmpty() &&
        (energyEv.first() >= window.high || energyEv.last() <= window.low);
    if (separate) {
        int index = int(project_->groups.size()) + 1;
        QString label;
        do {
            label = tr("能区 %1").arg(index++);
        } while (std::any_of(project_->groups.cbegin(), project_->groups.cend(),
                             [&](const auto &entry) { return entry.name == label; }));
        target = newPrefix + label;
    }
    overview_ = false;
    showSampleBrowser(false);
    applyImports({std::move(row)}, {target}, true);
    if (separate)
        feedback(tr("与原能区没有交集，已在新能区加入 %1。").arg(name));
    else if (!hadHorizontalRange && group()->plot.xRange)
        feedback(tr("已聚焦原能区。双击谱图可查看完整范围。"));
    else
        feedback(tr("已加入数据比较 · %1").arg(name));
    return {};
}

void ProjectWindow::applyImports(QVector<ImportRow> rows, const QStringList &targets, bool selectAdded) {
    if (!project_)
        return;
    auto before = snapshot();
    const auto previous = project_->activeGroup;
    QString firstGroup;
    // Group creation may reallocate the vector. Keep indices so assigning one
    // group per crystal stays linear and never retains a dangling pointer.
    QHash<QString, qsizetype> destinations;
    for (qsizetype i = 0; i < project_->groups.size(); ++i) {
        const auto &entry = project_->groups.at(i);
        destinations.insert(entry.id, i);
        const auto key = entry.unclassified ? unclassified : newPrefix + entry.name;
        if (!destinations.contains(key))
            destinations.insert(key, i);
    }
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
        if (!destinations.contains(key)) {
            if (key != unclassified && !key.startsWith(newPrefix))
                continue;
            auto &created = project_->addGroup();
            created.name = key == unclassified ? tr("未归类") : key.mid(newPrefix.size());
            created.unclassified = key == unclassified;
            destinations.insert(key, project_->groups.size() - 1);
        }
        auto *destination = &project_->groups[destinations.value(key)];
        if (source.edge.isEmpty() && key != unclassified && !row.edgeHint.isEmpty() &&
            destination->name.compare(row.edgeHint, Qt::CaseInsensitive) == 0) {
            source.edge = row.edgeHint;
            source.edgeConfirmed = true;
        }
        SpectrumSeries series;
        series.id = newId();
        series.sourcePath = source.path;
        series.channel = row.column;
        series.displayName = row.name;
        series.colorKey = RootStyle::seriesColor(destination->series.size(), destination->palette).name();
        series.available = true;
        series.source = source;
        const auto dataKey = series.dataKey();
        if (!files_.contains(dataKey))
            files_.insert(dataKey, row.spectrum);
        if (!project_->sourceCache.contains(dataKey))
            project_->sourceCache.insert(dataKey, row.spectrum);
        if (usesReference(destination->comparison.mode) && destination->comparison.reference.isEmpty())
            destination->comparison.reference = series.id;
        if (selectAdded) {
            auto &selection = sessions_[destination->id];
            selection.selected = {series.id};
            selection.anchor = series.id;
            // Keep a narrow edge readable when appending a full Compton scan.
            // Change the display only, respecting manual zoom and explicit axis limits.
            if (!selection.view && !destination->plot.xRange && !destination->series.isEmpty()) {
                const auto previousRange = groupExtent(*destination);
                const auto &x = row.spectrum.energy;
                if (previousRange && previousRange->valid() && x.first() <= previousRange->low &&
                    x.last() >= previousRange->high &&
                    x.last() - x.first() > 2. * (previousRange->high - previousRange->low))
                    destination->plot.xRange = previousRange;
            }
            // A shell below threshold can be identically zero. Its area cannot normalize it.
            const auto &values = row.spectrum.values.front();
            if (std::all_of(values.cbegin(), values.cend(), [](double value) { return value == 0.; })) {
                Normalization raw;
                raw.mode = NormalizationMode::None;
                series.normalizationOverride = SeriesNormalization{
                    {row.spectrum.energy.first(), row.spectrum.energy.last()}, raw};
            }
        }
        destination->series.append(std::move(series));
        if (firstGroup.isEmpty())
            firstGroup = destination->id;
        ++added;
    }
    project_->activeGroup = firstGroup.isEmpty() ? previous : firstGroup;
    if (embedded_ && !dirty_ && added && before.project.groups.size() == 1 &&
        project_->groups.size() > 1 && project_->groups.front().series.isEmpty() &&
        project_->groups.front().name == tr("能区 %1").arg(1)) {
        sessions_.remove(project_->groups.front().id);
        project_->groups.removeFirst();
    }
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
    if (existing == active->series.cend() || (existing->source && existing->source->inProject()))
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
        auto ready = std::find_if(rows.cbegin(), rows.cend(), [&series](const ImportRow &row) {
            return row.error.isEmpty() && row.column == series.channel;
        });
        if (ready == rows.cend())
            ready = std::find_if(rows.cbegin(), rows.cend(), [&series](const ImportRow &row) {
                return row.error.isEmpty() && row.columns.contains(series.channel);
            });
        if (ready == rows.cend()) {
            const auto reason = !rows.isEmpty() && !rows.front().error.isEmpty() ? rows.front().error
                : tr("新文件中没有原来的通道。");
            feedback(reason, true);
            return;
        }
        auto row = *ready;
        if (row.column != series.channel)
            selectImportChannel(row, series.channel);
        const bool sameData = row.source.sha256 == beforeHash ||
            (beforeHash.isEmpty() && fingerprint(oldData, series.channel) == fingerprint(row.spectrum, series.channel));
        if (sameData && (!series.source || (sameMetadata(*series.source, row.source) &&
                                           series.source->crystalConflict == row.source.crystalConflict))) {
            feedback(tr("来源内容一致。"));
            return;
        }

        auto *prompt = new QMenu(this);
        prompt->setObjectName("ReloadSourceMenu");
        prompt->setAttribute(Qt::WA_DeleteOnClose);
        auto *notice = prompt->addAction(sameData ? tr("来源元数据已变化") : tr("来源文件的 SHA256 已变化"));
        notice->setEnabled(false);
        auto *refresh = prompt->addAction(tr("刷新数据"));
        refresh->setObjectName("RefreshSourceData");
        auto *keep = prompt->addAction(tr("保留旧数据"));
        keep->setObjectName("KeepSourceData");
        connect(keep, &QAction::triggered, this, [this] { feedback(tr("已保留旧数据。")); });
        connect(refresh, &QAction::triggered, this, [this, row, series, groupId] {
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
    watcher->setFuture(QtConcurrent::run([path = series.sourcePath, reader = nativeReader_] {
        auto rows = inspectImports({path}, {}, reader);
        if (rows.size() == 1 && rows[0].product == Product::Crystal && rows[0].error.isEmpty() &&
            rows[0].column == rows[0].spectrum.defaultChannel) {
            // Check an individual crystal against its table without replacing its chosen source.
            auto &single = rows[0];
            const auto sibling = QFileInfo(path).dir().filePath("spectrum_all_data.txt");
            if (QFileInfo::exists(sibling)) {
                for (const auto &candidate : inspectImports({sibling})) {
                    if (candidate.error.isEmpty() && candidate.source.crystal == single.source.crystal) {
                        single.source.crystalConflict = fingerprint(candidate.spectrum, candidate.column)
                            != fingerprint(single.spectrum, single.column);
                        break;
                    }
                }
            }
        }
        return rows;
    }));
}
} // namespace compare
