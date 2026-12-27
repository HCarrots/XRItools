#include "SampleBrowser.h"
#include "Save.h"
#include "SpectrumPlot.h"
#include "UiTheme.h"
#include "WorkflowUi.h"
#include <QFileSystemWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <algorithm>
#include <utility>

namespace {
QLabel *heading(const QString &text) {
    auto *label = new QLabel(text);
    auto font = label->font();
    font.setBold(true);
    label->setFont(font);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QVBoxLayout *panel(QSplitter *split) {
    auto *frame = new QWidget;
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    split->addWidget(frame);
    return layout;
}
} // namespace

SampleBrowser::SampleBrowser(QWidget *parent) : QWidget(parent) {
    setObjectName("ComparisonSampleBrowser");
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 6);
    layout->setSpacing(8);
    auto *top = new QHBoxLayout;
    auto *title = heading(tr("数据比较"));
    title->setFont(UiTheme::font(17));
    top->addWidget(title);
    top->addSpacing(8);
    m_directory = new QLineEdit;
    m_directory->setObjectName("ComparisonRoot");
    m_directory->setAccessibleName(tr("谱线目录"));
    m_directory->setPlaceholderText(tr("选择工作区或谱学结果目录，也可将目录拖到此处"));
    m_directory->setMinimumWidth(80);
    top->addWidget(m_directory, 1);
    const auto makeButton = [](const char *id, const char *icon, const QString &text) {
        auto *item = WorkflowUi::button(icon, text);
        item->setObjectName(id);
        item->setAutoDefault(false);
        return item;
    };
    auto *folder = makeButton("CompareImportFolder", "folder-open", tr("选择目录…"));
    auto *refreshButton = makeButton("CompareRefresh", "rotate-ccw", tr("刷新"));
    refreshButton->setToolTip(tr("重新扫描目录及其子目录  (F5)"));
    m_home = makeButton("CompareWorkspaceRoot", "layers", tr("返回工作区"));
    auto *files = makeButton("CompareImportFiles", "plus", tr("导入谱文件…"));
    files->setToolTip(tr("实验谱和计算谱可一起导入。无表头时第一列按能量 (eV) 读取，其他列作为信号。"));
    auto *legacy = makeButton("CompareImportLegacy", "download", tr("导入旧版比较…"));
    for (auto *button : {folder, refreshButton, m_home, files, legacy})
        top->addWidget(button);
    layout->addLayout(top);

    auto *split = new QSplitter(Qt::Horizontal);
    split->setObjectName("SampleBrowserSplit");
    split->setChildrenCollapsible(false);
    split->setHandleWidth(8);
    auto *left = panel(split);
    left->addWidget(heading(tr("谱线来源")));
    m_sampleList = new QListWidget;
    m_sampleList->setObjectName("ComparisonSamples");
    m_sampleList->setMinimumWidth(120);
    m_sampleList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_sampleList->setTextElideMode(Qt::ElideMiddle);
    m_sampleList->setUniformItemSizes(true);
    m_sampleList->setSpacing(1);
    left->addWidget(m_sampleList, 1);
    m_checkedOnly = new QPushButton(tr("仅看已勾选"));
    m_checkedOnly->setObjectName("OnlyCheckedSamples");
    m_checkedOnly->setCheckable(true);
    m_checkedOnly->setEnabled(false);
    m_checkedOnly->setToolTip(tr("临时显示所有样品中已勾选的谱线，再次点击恢复筛选。"));
    left->addWidget(m_checkedOnly);

    auto *middle = panel(split);
    auto *filters = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setObjectName("FilterSampleSpectra");
    m_search->setPlaceholderText(tr("检索样品、能区、扫描号或路径  Ctrl+F"));
    m_search->setClearButtonEnabled(true);
    filters->addWidget(m_search, 1);
    m_type = new QComboBox;
    m_type->setObjectName("SpectrumTypeFilter");
    m_type->addItem(tr("全部类型"), -1);
    for (auto kind :
         {SampleCatalog::Kind::Total, SampleCatalog::Kind::NearEdge, SampleCatalog::Kind::Crystals,
          SampleCatalog::Kind::Air, SampleCatalog::Kind::Reference})
        m_type->addItem(kindLabel(kind), int(kind));
    filters->addWidget(m_type);
    middle->addLayout(filters);
    m_results = new QTreeWidget;
    m_results->setObjectName("SampleSpectra");
    m_results->setRootIsDecorated(false);
    m_results->setUniformRowHeights(true);
    m_results->setAlternatingRowColors(true);
    m_results->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_results->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_results->setTextElideMode(Qt::ElideMiddle);
    m_results->setHeaderLabels({tr("样品 / 来源"), tr("测量"), tr("类型"), tr("扫描号 / 文件"), tr("修改时间")});
    m_results->setMinimumWidth(260);
    m_results->header()->setStretchLastSection(false);
    m_results->header()->setMinimumSectionSize(52);
    m_results->header()->resizeSection(0, 142);
    m_results->header()->resizeSection(
        1, std::max(78, m_results->header()->fontMetrics().horizontalAdvance(tr("测量")) + 30));
    m_results->header()->resizeSection(2, 74);
    m_results->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_results->header()->resizeSection(4, 129);
    m_results->setSortingEnabled(true);
    // Keep total and near-edge spectra ahead of the per-crystal tables
    // until the user explicitly selects a column to sort by.
    m_results->sortByColumn(-1, Qt::AscendingOrder);
    middle->addWidget(m_results, 1);
    m_empty = new QLabel(m_results->viewport());
    m_empty->setObjectName("SampleBrowserEmpty");
    m_empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setMargin(15);
    m_empty->setWordWrap(true);
    auto *messageLayout = new QVBoxLayout(m_results->viewport());
    messageLayout->addWidget(m_empty);
    auto *right = panel(split);
    auto *columns = new QHBoxLayout;
    columns->addWidget(heading(tr("原始预览")));
    m_channel = new QComboBox;
    m_channel->setObjectName("PreviewSpectrumChannel");
    m_channel->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_channel->setMinimumContentsLength(6);
    m_channel->setToolTip(tr("切换预览列，导入时可再次选择。"));
    columns->addWidget(m_channel, 1);
    right->addLayout(columns);
    m_plot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_plot->setObjectName("SampleSpectrumPreview");
    m_plot->setMinimumSize(220, 155);
    m_plot->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    m_plot->setFineGrid(true);
    right->addWidget(m_plot, 1);
    m_previewMessage = new QLabel(tr("选中谱线查看预览"));
    m_previewMessage->setAlignment(Qt::AlignCenter);
    m_previewMessage->setWordWrap(true);
    m_previewMessage->setTextFormat(Qt::PlainText);
    right->addWidget(m_previewMessage, 1);
    m_previewInfo = new QLabel;
    m_previewInfo->setObjectName("SampleSpectrumInfo");
    m_location = new QLabel;
    m_location->setObjectName("SampleSpectrumSource");
    for (auto *label : {m_previewInfo, m_location}) {
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        right->addWidget(label);
    }
    m_location->setMaximumHeight(74);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 3);
    split->setStretchFactor(2, 2);
    split->setSizes({205, 600, 390});
    layout->addWidget(split, 1);

    auto *bottom = new QHBoxLayout;
    m_status = new QLabel;
    m_status->setObjectName("SampleCatalogStatus");
    m_status->setTextFormat(Qt::PlainText);
    m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bottom->addWidget(m_status, 1);
    m_selectAll = new QPushButton(tr("勾选可见项"));
    m_selectAll->setObjectName("CheckVisibleSpectra");
    m_clear = new QPushButton(tr("清空勾选"));
    m_clear->setObjectName("ClearSampleSpectra");
    bottom->addWidget(m_selectAll);
    bottom->addWidget(m_clear);
    m_summary = new QLabel;
    m_summary->setObjectName("SampleSpectraSelection");
    bottom->addWidget(m_summary);
    bottom->addSpacing(6);
    m_return = makeButton("ReturnToComparison", "chevron-left", tr("返回当前比较"));
    m_compare = makeButton("CompareFromSamples", "chart-line", tr("比较所选"));
    m_compare->setToolTip(tr("在导入清单中确认通道和能区，双击谱线也可进入。"));
    UiTheme::setTone(m_compare, UiTheme::Tone::Active);
    bottom->addWidget(m_return);
    bottom->addWidget(m_compare);
    layout->addLayout(bottom);
    m_plot->hide();
    m_return->hide();
    m_home->hide();
    m_channel->setEnabled(false);
    m_compare->setEnabled(false);
    m_selectAll->setEnabled(false);
    m_clear->setEnabled(false);
    m_watcher = new QFileSystemWatcher(this);
    m_rescan = new QTimer(this);
    m_rescan->setSingleShot(true);
    m_rescan->setInterval(550);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (isVisible())
            m_rescan->start();
    });
    connect(m_rescan, &QTimer::timeout, this, [this] {
        if (!isVisible())
            return;
        if (m_scanning || (m_directory->hasFocus() && m_directory->isModified()))
            m_rescan->start();
        else
            refresh();
    });

    connect(folder, &QPushButton::clicked, this, [this] {
        const auto path = SavePaths::manualDirectory(this, tr("选择样品或谱学结果目录"), m_root);
        if (!path.isEmpty())
            setDirectory(path);
    });
    connect(m_directory, &QLineEdit::returnPressed, this,
            [this] { setDirectory(QDir::fromNativeSeparators(m_directory->text().trimmed())); });
    connect(m_home, &QPushButton::clicked, this, [this] { setDirectory(m_defaultRoot); });
    connect(refreshButton, &QPushButton::clicked, this, &SampleBrowser::refresh);
    connect(files, &QPushButton::clicked, this, [this] {
        const auto paths = QFileDialog::getOpenFileNames(this, tr("添加谱"), m_root, tr("所有文件 (*)"));
        if (!paths.isEmpty())
            emit openRequested(paths, {});
    });
    connect(legacy, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("导入旧版比较文件"), m_root,
                                                       tr("旧版比较文件 (*.compare.json)"));
        if (!path.isEmpty())
            emit openRequested({path}, {});
    });
    connect(m_return, &QPushButton::clicked, this, &SampleBrowser::returnRequested);
    connect(m_compare, &QPushButton::clicked, this, &SampleBrowser::compareChecked);
    connect(m_selectAll, &QPushButton::clicked, this, [this] { selectVisible(true); });
    connect(m_clear, &QPushButton::clicked, this, [this] { selectVisible(false); });
    connect(m_checkedOnly, &QPushButton::toggled, this, &SampleBrowser::filter);
    connect(m_type, &QComboBox::currentIndexChanged, this, &SampleBrowser::filter);
    connect(m_search, &QLineEdit::textChanged, this, &SampleBrowser::filter);
    connect(m_sampleList, &QListWidget::currentRowChanged, this, &SampleBrowser::filter);
    connect(m_results, &QTreeWidget::currentItemChanged, this, &SampleBrowser::showPreview);
    connect(m_results, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int col) {
        const auto *row = entry(item);
        if (!row || col || !row->issue.isEmpty())
            return;
        if (item->checkState(0) == Qt::Checked)
            m_checked.insert(row->path);
        else
            m_checked.remove(row->path);
        if (m_checkedOnly->isChecked())
            filter();
        else
            updateSelection();
    });
    connect(m_results, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item, int) {
        if (item && !item->isDisabled()) {
            item->setCheckState(0, Qt::Checked);
            compareChecked();
        }
    });
    connect(m_channel, &QComboBox::currentIndexChanged, this, &SampleBrowser::plotChannel);
    connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated, this, &SampleBrowser::refresh);
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
        m_checkedOnly->setChecked(false);
        m_search->setFocus();
        m_search->selectAll();
    });
    connect(new QShortcut(QKeySequence("Ctrl+L"), this), &QShortcut::activated, this, [this] {
        m_directory->setFocus();
        m_directory->selectAll();
    });
}

SampleBrowser::~SampleBrowser() {
    if (m_cancel)
        m_cancel->store(true);
}

void SampleBrowser::setContext(const QString &root, const QList<SampleStore::Sample> &samples, bool canReturn,
                               const QString &preferred) {
    m_samples = samples;
    m_return->setVisible(canReturn);
    if (!m_initialized || m_defaultRoot != root) {
        m_defaultRoot = root;
        m_root = preferred.isEmpty() ? root : preferred;
        m_manual = !preferred.isEmpty() && m_root != root;
        if (m_root.isEmpty()) {
            const auto previous = StateStore::lastDirectory(StateStore::Directory::Comparison);
            if (QFileInfo(previous).isDir())
                m_root = previous;
        }
        m_initialized = true;
    }
    refresh();
}

void SampleBrowser::setDirectory(const QString &path) {
    const QFileInfo dir(path);
    if (!dir.isDir() || !dir.isReadable()) {
        m_status->setText(tr("无法读取所选目录"));
        m_status->setToolTip(QDir::toNativeSeparators(path));
        m_directory->setText(QDir::toNativeSeparators(m_root));
        return;
    }
    const auto root = dir.canonicalFilePath();
    if (root != m_root) {
        // Intersect the checked paths with the new catalog in fill(). This
        // keeps project spectra checked while browsing an external directory.
        if (m_sampleList->count()) {
            const QSignalBlocker list(m_sampleList);
            m_sampleList->setCurrentRow(0);
        }
        m_checkedOnly->setChecked(false);
        const QSignalBlocker block(m_search);
        m_search->clear();
        const QSignalBlocker kind(m_type);
        m_type->setCurrentIndex(0);
    }
    m_root = root;
    m_manual = m_defaultRoot.isEmpty() || QFileInfo(m_defaultRoot).canonicalFilePath() != root;
    StateStore::setLastDirectory(StateStore::Directory::Comparison, m_root);
    emit directoryChanged(m_root);
    refresh();
}

void SampleBrowser::refresh() {
    m_rescan->stop();
    if (m_cancel)
        m_cancel->store(true);
    m_cancel = std::make_shared<std::atomic_bool>(false);
    m_directory->setText(QDir::toNativeSeparators(m_root));
    m_directory->setCursorPosition(m_directory->text().size());
    m_directory->setToolTip(m_directory->text());
    m_home->setVisible(m_manual && !m_defaultRoot.isEmpty());
    m_home->setToolTip(QDir::toNativeSeparators(m_defaultRoot));
    m_status->setText(tr("正在读取项目和目录中的谱线…"));
    m_scanning = true;
    m_results->setEnabled(false);
    m_compare->setEnabled(false);
    m_selectAll->setEnabled(false);
    auto *watch = new QFutureWatcher<SampleCatalog>(this);
    connect(watch, &QFutureWatcher<SampleCatalog>::finished, this, [this, watch, cancel = m_cancel] {
        watch->deleteLater();
        if (cancel->load())
            return;
        m_scanning = false;
        m_results->setEnabled(true);
        fill(watch->result());
    });
    const auto active = m_samples;
    watch->setFuture(QtConcurrent::run(
        [root = m_root, active, cancel = m_cancel] { return SampleCatalog::scan(root, active, *cancel); }));
}

QString SampleBrowser::kindLabel(SampleCatalog::Kind kind) const {
    switch (kind) {
    case SampleCatalog::Kind::Total:
        return tr("总谱");
    case SampleCatalog::Kind::NearEdge:
        return tr("近边谱");
    case SampleCatalog::Kind::Crystals:
        return tr("逐晶体");
    case SampleCatalog::Kind::Air:
        return tr("空气背景");
    case SampleCatalog::Kind::Reference:
        return tr("谱文件");
    }
    return {};
}

const SampleCatalog::Entry *SampleBrowser::entry(QTreeWidgetItem *item) const {
    if (!item)
        return nullptr;
    const int i = item->data(0, Qt::UserRole).toInt();
    return i >= 0 && i < m_catalog.entries.size() ? &m_catalog.entries.at(i) : nullptr;
}

void SampleBrowser::fill(SampleCatalog catalog) {
    const auto watching = m_watcher->directories();
    const QSet<QString> oldSet(watching.cbegin(), watching.cend());
    const QSet<QString> newSet(catalog.directories.cbegin(), catalog.directories.cend());
    const auto remove = (oldSet - newSet).values(), add = (newSet - oldSet).values();
    if (!remove.isEmpty())
        m_watcher->removePaths(remove);
    if (!add.isEmpty())
        m_watcher->addPaths(add);
    const auto *previous = entry(m_results->currentItem());
    const auto previousPath = previous ? previous->path : QString{};
    const auto sample =
        m_sampleList->currentItem() ? m_sampleList->currentItem()->data(Qt::UserRole).toString() : QString{};
    m_catalog = std::move(catalog);
    {
        const QSignalBlocker block(m_results), listBlock(m_sampleList);
        m_results->setSortingEnabled(false);
        m_results->clear();
        m_sampleList->clear();
        QHash<QString, int> counts;
        QSet<QString> available;
        for (int i = 0; i < m_catalog.entries.size(); ++i) {
            const auto &row = m_catalog.entries.at(i);
            const auto file = QFileInfo(row.path);
            auto detail = row.scan;
            if (row.kind == SampleCatalog::Kind::Crystals) {
                const auto crystal =
                    file.fileName().compare("spectrum_all_data.txt", Qt::CaseInsensitive) == 0
                        ? tr("全部晶体")
                    : file.suffix().compare("txt", Qt::CaseInsensitive) == 0
                        ? file.completeBaseName().section('_', 0, 0)
                        : file.fileName();
                detail = crystal + (row.scan.isEmpty() ? QString{} : " · " + row.scan);
            } else if (detail.isEmpty())
                detail = file.fileName();
            if (!row.variant.isEmpty())
                detail = row.variant + " · " + detail;
            if (row.embedded)
                detail = row.kind == SampleCatalog::Kind::Total ? tr("项目内 · 原始谱") : tr("项目内 · 扣背景谱");
            auto *item = new QTreeWidgetItem(m_results, {row.sample, row.measurement, kindLabel(row.kind),
                                                         row.issue.isEmpty() ? detail : row.issue,
                                                         row.modified.toString("yyyy-MM-dd HH:mm")});
            item->setData(0, Qt::UserRole, i);
            const auto path = row.embedded ? detail : QDir::toNativeSeparators(row.path);
            for (int c = 0; c < m_results->columnCount(); ++c)
                item->setToolTip(c, item->text(c) + "\n" + path);
            if (row.issue.isEmpty()) {
                item->setCheckState(0, m_checked.contains(row.path) ? Qt::Checked : Qt::Unchecked);
                available.insert(row.path);
            } else {
                item->setDisabled(true);
                m_catalog.warnings.append(row.issue + " · " + path);
            }
            ++counts[row.sample];
            if (row.path == previousPath)
                m_results->setCurrentItem(item);
        }
        m_checked.intersect(available);
        m_results->setSortingEnabled(true);
        m_sampleList->addItem(tr("全部来源  (%1)").arg(m_catalog.samples.size()));
        int selected = 0;
        for (const auto &name : std::as_const(m_catalog.samples)) {
            auto *item =
                new QListWidgetItem(name + "   (" + QString::number(counts.value(name)) + ')', m_sampleList);
            item->setData(Qt::UserRole, name);
            item->setToolTip(name);
            if (sample == name)
                selected = m_sampleList->count() - 1;
        }
        m_sampleList->setCurrentRow(selected);
    }
    m_status->setToolTip(m_catalog.warnings.mid(0, 10).join('\n'));
    filter();
    showPreview();
}

void SampleBrowser::filter() {
    if (m_checked.isEmpty()) {
        const QSignalBlocker blocked(m_checkedOnly);
        m_checkedOnly->setChecked(false);
    }
    const bool checkedOnly = m_checkedOnly->isChecked();
    m_sampleList->setDisabled(checkedOnly);
    m_search->setDisabled(checkedOnly);
    m_type->setDisabled(checkedOnly);
    const auto sample =
        m_sampleList->currentItem() ? m_sampleList->currentItem()->data(Qt::UserRole).toString() : QString{};
    const auto query = m_search->text().trimmed();
    const auto type = m_type->currentData().toInt();
    QTreeWidgetItem *first = nullptr;
    int visible = 0;
    const QSignalBlocker block(m_results);
    for (int i = 0; i < m_results->topLevelItemCount(); ++i) {
        auto *item = m_results->topLevelItem(i);
        const auto &row = *entry(item);
        const auto matches = [&](const QString &value) { return value.contains(query, Qt::CaseInsensitive); };
        const bool show =
            checkedOnly
                ? m_checked.contains(row.path)
                : (sample.isEmpty() || row.sample == sample) && (type < 0 || int(row.kind) == type) &&
                      (query.isEmpty() || matches(row.sample) || matches(row.measurement) ||
                       matches(row.scan) || matches(row.path) || matches(QDir::toNativeSeparators(row.path)));
        item->setHidden(!show);
        if (show) {
            ++visible;
            if (!first && !item->isDisabled())
                first = item;
        }
    }
    if (!m_results->currentItem() || m_results->currentItem()->isHidden()) {
        m_results->setCurrentItem(first);
        showPreview();
    }
    m_empty->setVisible(!visible);
    if (!visible) {
        if (m_catalog.entries.isEmpty())
            m_empty->setText(
                m_root.isEmpty()
                    ? tr("选择样品目录或拖入结果文件夹。\n程序会自动查找子目录中的谱线。")
                    : tr("目录中没有找到可比较的谱线。\n可切换目录，或先在谱学中保存总谱或近边谱。"));
        else
            m_empty->setText(tr("没有符合条件的谱线。请切换样品或调整筛选条件。"));
    }
    if (!m_scanning) {
        m_status->setText(
            tr("%1 个来源  ·  显示 %2 / %3 项")
                .arg(m_catalog.samples.size())
                .arg(visible)
                .arg(m_catalog.entries.size()) +
            (m_catalog.warnings.isEmpty() ? QString{} : tr("  ·  %1 项异常").arg(m_catalog.warnings.size())));
        m_selectAll->setEnabled(!checkedOnly && first != nullptr);
    }
    updateSelection();
}

void SampleBrowser::selectVisible(bool checked) {
    const QSignalBlocker block(m_results);
    for (int i = 0; i < m_results->topLevelItemCount(); ++i) {
        auto *item = m_results->topLevelItem(i);
        if (item->isDisabled() || (checked && item->isHidden()))
            continue;
        item->setCheckState(0, checked ? Qt::Checked : Qt::Unchecked);
        if (checked)
            m_checked.insert(entry(item)->path);
    }
    if (!checked)
        m_checked.clear();
    if (m_checkedOnly->isChecked())
        filter();
    else
        updateSelection();
}

void SampleBrowser::updateSelection() {
    m_checkedOnly->setEnabled(!m_checked.isEmpty());
    QSet<QString> samples;
    for (const auto &row : std::as_const(m_catalog.entries))
        if (m_checked.contains(row.path))
            samples.insert(row.sample);
    m_summary->setText(tr("已勾选 %1 项 · %2 个来源").arg(m_checked.size()).arg(samples.size()));
    m_clear->setEnabled(!m_checked.isEmpty());
    m_compare->setEnabled(!m_scanning && !m_checked.isEmpty());
}

void SampleBrowser::showPreview() {
    const auto request = ++m_previewId;
    m_previewPending = false;
    const auto *row = entry(m_results->currentItem());
    m_spectrum = {};
    m_channel->clear();
    m_channel->setDisabled(true);
    m_previewInfo->clear();
    m_location->clear();
    m_plot->hide();
    m_previewMessage->show();
    if (!row || m_results->currentItem()->isHidden() || !row->issue.isEmpty()) {
        m_previewMessage->setText(row && !row->issue.isEmpty() ? row->issue : tr("选中谱线查看预览"));
        return;
    }
    m_previewMessage->setText(tr("正在读取谱线…"));
    m_previewPending = true;
    const auto path = row->path;
    const auto native = row->embedded ? tr("项目内 · %1 · %2").arg(row->sample, row->measurement) :
                                        QDir::toNativeSeparators(path);
    m_location->setToolTip(native);
    m_location->setText(m_location->fontMetrics().elidedText(
        row->embedded ? native : QDir::toNativeSeparators(m_root.isEmpty() ? path : QDir(m_root).relativeFilePath(path)),
        Qt::ElideMiddle, std::max(180, m_location->width() - 8)));
    // Debounce keyboard navigation. A late worker cannot overwrite a newer selection.
    QTimer::singleShot(75, this, [this, request, path] {
        if (request != m_previewId)
            return;
        auto *watch = new QFutureWatcher<compare::SpectrumFile>(this);
        connect(watch, &QFutureWatcher<compare::SpectrumFile>::finished, this, [this, watch, request] {
            watch->deleteLater();
            if (request != m_previewId)
                return;
            m_previewPending = false;
            m_spectrum = watch->result();
            if (!m_spectrum.error.isEmpty() || m_spectrum.energy.isEmpty() || m_spectrum.channels.isEmpty()) {
                m_previewMessage->setText(m_spectrum.error.isEmpty() ? tr("没有可预览的数值列。")
                                                                     : m_spectrum.error);
                return;
            }
            const QSignalBlocker block(m_channel);
            m_channel->addItems(m_spectrum.channels);
            auto selected = m_channel->findText(m_spectrum.defaultChannel);
            if (selected < 0)
                for (int i = 0; i < m_channel->count(); ++i)
                    if (m_channel->itemText(i).endsWith("_corrected")) {
                        selected = i;
                        break;
                    }
            m_channel->setCurrentIndex(std::max(0, selected));
            m_channel->setEnabled(m_channel->count() > 1);
            plotChannel();
        });
        watch->setFuture(QtConcurrent::run([path] {
            const auto suffix = QFileInfo(path).suffix().toLower();
            if (suffix == "h5" || suffix == "hdf5") {
                compare::SourceSnapshot source;
                return SampleCatalog::readHdf(path, source).value_or(compare::SpectrumFile{});
            }
            return compare::SpectrumFile::read(path, true);
        }));
    });
}

void SampleBrowser::plotChannel() {
    const auto index = m_channel->currentIndex();
    const auto *row = entry(m_results->currentItem());
    if (!row || index < 0 || index >= m_spectrum.values.size() || m_spectrum.energy.isEmpty())
        return;
    m_previewMessage->hide();
    m_plot->show();
    m_channel->setToolTip(m_channel->currentText());
    m_plot->setCurves({{m_channel->currentText(), m_spectrum.energy, m_spectrum.values.at(index),
                        QColor("#205ea3"), false, SpectrumCurve::Draw::Line}},
                      {}, tr("能量 (eV)"), tr("信号"));
    m_previewInfo->setText(row->sample + (row->measurement.isEmpty() ? QString{} : " · " + row->measurement) +
                           "\n" +
                           tr("%1 – %2 eV  ·  %3 个点  ·  %4 列")
                               .arg(m_spectrum.energy.first(), 0, 'g', 7)
                               .arg(m_spectrum.energy.last(), 0, 'g', 7)
                               .arg(m_spectrum.energy.size())
                               .arg(m_spectrum.channels.size()) +
                           (m_spectrum.warnings.isEmpty() ? QString{} : "\n" + m_spectrum.warnings.join(" · ")));
}

void SampleBrowser::compareChecked() {
    if (m_checked.isEmpty() || m_scanning)
        return;
    QStringList paths;
    QHash<QString, QString> labels, projectPaths;
    QHash<QString, int> counts;
    const auto baseLabel = [](const SampleCatalog::Entry &row) {
        return row.sample + (row.measurement.isEmpty() ? QString{} : " · " + row.measurement);
    };
    for (const auto &row : std::as_const(m_catalog.entries))
        if (m_checked.contains(row.path))
            ++counts[baseLabel(row)];
    QSet<QString> used;
    for (int i = 0; i < m_results->topLevelItemCount(); ++i) {
        const auto &row = *entry(m_results->topLevelItem(i));
        if (!m_checked.contains(row.path))
            continue;
        paths.append(row.path);
        auto label = baseLabel(row);
        if (row.embedded) {
            label += " · " + (row.kind == SampleCatalog::Kind::Total ? tr("原始谱") : tr("扣背景谱"));
        } else if (counts.value(label) > 1) {
            const auto detail = !row.variant.isEmpty() ? row.variant
                                : (!row.scan.isEmpty() && row.scan.size() <= 28)
                                    ? row.scan
                                    : row.modified.toString("MM-dd HH:mm:ss");
            label += " · " + detail;
        }
        const auto base = label;
        for (int number = 2; used.contains(label); ++number)
            label = base + " (" + QString::number(number) + ')';
        used.insert(label);
        const auto path = QFileInfo(row.path).canonicalFilePath();
        labels.insert(path, label);
        // Keep the measurement key, session checksum and spectrum kind only.
        if (row.embedded)
            projectPaths.insert(path, compare::projectSpectrumPrefix + row.path.section('/', -3));
    }
    emit openRequested(paths, labels, projectPaths);
}
