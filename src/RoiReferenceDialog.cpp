#include "RoiReferenceDialog.h"
#include "SpotMaskView.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <algorithm>
#include <utility>

namespace {
enum SearchScope { AllRows = -1, SelectedRows = -2 };

QString xy(QPointF point) {
    return QStringLiteral("%1, %2").arg(point.x(), 0, 'f', 1).arg(point.y(), 0, 'f', 1);
}
} // namespace

RoiReferencePicker::RoiReferencePicker(const QVector<QSize> &sizes, const QString &source, bool allowOff,
                                       QWidget *parent)
    : QWidget(parent), m_sizes(sizes) {
    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(new QLabel(tr("参考位置")));
    m_choice = new QComboBox;
    m_choice->setObjectName("RoiReferenceChoice");
    m_choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_choice->setMinimumContentsLength(17);
    m_choice->addItem(allowOff ? tr("关闭") : tr("请选择参考 ROI"));
    m_choice->addItem(tr("内置 · 2026-12-28"), RoiReference::builtinPath());
    layout->addWidget(m_choice, 1);
    auto browse = WorkflowUi::button("folder-open", tr("载入参考…"));
    browse->setObjectName("LoadReferenceRoi");
    browse->setToolTip(tr("只读取有效晶体的位置和形状，不改变已有 ROI。"));
    layout->addWidget(browse);
    connect(m_choice, &QComboBox::currentIndexChanged, this,
            [this](int index) { loadFile(m_choice->itemData(index).toString()); });
    connect(browse, &QPushButton::clicked, this, [this, source] {
        auto dir = WorkspacePaths::directory(WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Config);
        if (dir.isEmpty())
            dir = QFileInfo(source).absolutePath();
        const auto file =
            QFileDialog::getOpenFileName(this, tr("选择参考 ROI"), dir, tr("XRI ROI (*.roi.json *.json)"));
        if (!file.isEmpty())
            loadFile(file);
    });
}

QString RoiReferencePicker::path() const {
    return m_choice->itemData(m_index).toString();
}

bool RoiReferencePicker::loadFile(const QString &path) {
    CrystalRois next;
    QString error;
    if (!path.isEmpty() && !RoiReference::load(path, m_sizes, next, error)) {
        const QSignalBlocker block(m_choice);
        m_choice->setCurrentIndex(m_index);
        emit failed(error);
        return false;
    }
    {
        const QSignalBlocker block(m_choice);
        if (!path.isEmpty() && path != RoiReference::builtinPath()) {
            if (m_choice->count() > 2)
                m_choice->removeItem(2);
            m_choice->addItem(QFileInfo(path).fileName(), path);
        }
        m_index = path.isEmpty() ? 0 : m_choice->findData(path);
        m_choice->setCurrentIndex(m_index);
        m_choice->setToolTip(path);
    }
    m_positions = std::move(next);
    emit changed();
    return true;
}

RoiReferenceDialog::RoiReferenceDialog(Input input, QWidget *parent)
    : QDialog(parent), m_input(std::move(input)) {
    setObjectName("RoiReferencePreview");
    const bool automatic = !m_input.manualReference;
    setWindowTitle(automatic ? tr("按参考位置粗配对") : tr("寻找临近光斑"));
    resize(1120, 700);
    auto layout = new QVBoxLayout(this);
    auto controls = new QHBoxLayout;
    if (automatic) {
        m_picker = new RoiReferencePicker(m_input.sizes, m_input.source, false, this);
        controls->addWidget(m_picker);
    }
    m_scope = new QComboBox;
    m_scope->setObjectName("RoiReferenceScope");
    m_scope->addItem(automatic ? tr("全部识别结果") : tr("全部晶体"), AllRows);
    if (!automatic && !m_input.selectedRows.isEmpty() && m_input.selectedRows.size() < m_input.rows.size())
        m_scope->addItem(tr("仅所选晶体"), SelectedRows);
    for (int d = 0; d < 2; ++d)
        if (std::any_of(m_input.rows.cbegin(), m_input.rows.cend(), [d](int i) { return int(i >= 60) == d; }))
            m_scope->addItem(SpotRoiPlan::name(d), d);
    m_scope->setVisible(!automatic || m_scope->count() > 2);
    controls->addWidget(m_scope);
    controls->addStretch();
    controls->addWidget(new QLabel(tr("匹配半径")));
    m_radius = new QSpinBox;
    m_radius->setObjectName("RoiSearchRadius");
    m_radius->setRange(1, 64);
    m_radius->setValue(18);
    m_radius->setSuffix(" px");
    m_radius->setKeyboardTracking(false);
    controls->addWidget(m_radius);
    m_estimate = new QCheckBox(tr("估计模组平移"));
    m_estimate->setObjectName("EstimateRoiModuleShift");
    m_estimate->setChecked(true);
    m_estimate->setToolTip(tr("至少 4 对位置一致才估计模组平移。匹配半径限制平移后的残差。"));
    controls->addWidget(m_estimate);
    layout->addLayout(controls);
    auto split = new QSplitter;
    split->setChildrenCollapsible(false);
    auto preview = new QWidget;
    auto left = new QVBoxLayout(preview);
    left->setContentsMargins(0, 0, 0, 0);
    auto tools = new QHBoxLayout;
    m_details = new QLabel;
    m_details->setObjectName("RoiMatchDetails");
    m_details->setWordWrap(true);
    tools->addWidget(m_details, 1);
    m_focus = new QCheckBox(tr("放大所选"));
    m_focus->setChecked(m_input.rows.size() == 1);
    tools->addWidget(m_focus);
    left->addLayout(tools);
    m_scene = new QGraphicsScene(this);
    m_view = new SpotMaskView(m_scene);
    m_view->setObjectName("RoiMatchView");
    m_view->setMinimumSize(260, 250);
    m_view->setBackgroundBrush(QColor("#161d27"));
    left->addWidget(m_view, 1);
    auto legend = new QLabel(automatic ? tr("虚线为参考位置，绿色为勾选的掩膜。点击表格核对每个晶体。")
                                       : tr("虚线为原位置，绿色为勾选的建议。已有 ROI 优先于参考位置。"));
    legend->setWordWrap(true);
    left->addWidget(legend);
    split->addWidget(preview);
    m_table = new QTableWidget(0, 6);
    m_table->setObjectName("RoiMatchProposals");
    m_table->setHorizontalHeaderLabels(
        {tr("采用"), tr("晶体"), tr("光斑"), tr("质心 X, Y"), tr("残差 / px"), tr("状态")});
    m_table->setColumnHidden(2, !automatic);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setMinimumWidth(370);
    split->addWidget(m_table);
    split->setSizes({510, 570});
    layout->addWidget(split, 1);
    auto actions = new QHBoxLayout;
    auto recommended = new QPushButton(tr("勾选建议"));
    auto none = new QPushButton(tr("全部取消勾选"));
    none->setObjectName("UncheckRoiMatches");
    recommended->setObjectName("CheckRoiMatches");
    actions->addWidget(recommended);
    actions->addWidget(none);
    m_summary = new QLabel;
    m_summary->setObjectName("RoiMatchSummary");
    m_summary->setWordWrap(true);
    actions->addWidget(m_summary, 1);
    m_apply = WorkflowUi::button("check", tr("应用勾选"), UiTheme::Tone::Ready);
    m_apply->setObjectName("ApplyRoiMatches");
    actions->addWidget(m_apply);
    auto cancel = new QPushButton(tr("取消"));
    cancel->setObjectName("CancelRoiMatches");
    actions->addWidget(cancel);
    layout->addLayout(actions);
    // Enter in the search radius editor must never accept a batch.
    for (auto *button : findChildren<QPushButton *>())
        button->setAutoDefault(false);
    auto check = [this](bool on) {
        const QSignalBlocker block(m_table);
        for (int i = 0; i < m_proposals.size(); ++i) {
            if (on)
                m_unchecked.remove(m_proposals[i].row);
            else
                m_unchecked.insert(m_proposals[i].row);
            if (m_proposals[i].available())
                m_table->item(i, 0)->setCheckState(on && m_proposals[i].issue.isEmpty() ? Qt::Checked
                                                                                        : Qt::Unchecked);
        }
        updateCount();
        draw();
    };
    connect(recommended, &QPushButton::clicked, this, [check] { check(true); });
    connect(none, &QPushButton::clicked, this, [check] { check(false); });
    connect(m_apply, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_radius, &QSpinBox::valueChanged, this, &RoiReferenceDialog::recompute);
    connect(m_estimate, &QCheckBox::toggled, this, &RoiReferenceDialog::recompute);
    connect(m_scope, &QComboBox::currentIndexChanged, this, &RoiReferenceDialog::recompute);
    connect(m_focus, &QCheckBox::toggled, this, [this] {
        m_detector = -1;
        draw();
    });
    connect(m_table, &QTableWidget::currentCellChanged, this, &RoiReferenceDialog::draw);
    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() != 0)
            return;
        const auto row = m_proposals[item->row()].row;
        if (item->checkState() == Qt::Unchecked)
            m_unchecked.insert(row);
        else
            m_unchecked.remove(row);
        updateCount();
        draw();
    });
    m_view->pick = [this](QPoint point, QGraphicsItem *) {
        // A translated spot may lie inside a different crystal's reference
        // box. Prefer its actual pixels, then fall back to a nearby box.
        int fallback = -1;
        for (int i = 0; i < m_proposals.size(); ++i) {
            const auto &p = m_proposals[i];
            if (int(p.row >= 60) != m_detector)
                continue;
            if (p.target.rect.contains(point) && (p.target.mask.isEmpty() || p.target.mask.contains(point))) {
                m_table->setCurrentCell(i, 1);
                return;
            }
            if (fallback < 0 && (p.origin.rect.contains(point) || p.target.rect.contains(point)))
                fallback = i;
        }
        if (fallback >= 0)
            m_table->setCurrentCell(fallback, 1);
    };
    recompute();
    if (m_picker) {
        connect(m_picker, &RoiReferencePicker::changed, this, &RoiReferenceDialog::recompute);
        connect(m_picker, &RoiReferencePicker::failed, this, [this](const QString &message) {
            UiTheme::setStatus(m_summary, message, UiTheme::Tone::Warning);
        });
        m_picker->loadFile(m_input.referencePath.isEmpty() ? RoiReference::builtinPath()
                                                           : m_input.referencePath);
    }
}

QString RoiReferenceDialog::referencePath() const {
    return m_picker ? m_picker->path() : QString();
}

QVector<RoiReference::Proposal> RoiReferenceDialog::checked() const {
    QVector<RoiReference::Proposal> result;
    for (int i = 0; i < m_proposals.size(); ++i)
        if (m_proposals[i].available() && m_table->item(i, 0)->checkState() == Qt::Checked)
            result.append(m_proposals[i]);
    return result;
}

void RoiReferenceDialog::updateCount() {
    const auto count = checked().size();
    m_apply->setEnabled(count > 0);
    const auto text = tr("已勾选 %1 / %2 个晶体。未勾选的行保持原样。").arg(count).arg(m_proposals.size());
    UiTheme::setStatus(m_summary, text, count ? UiTheme::Tone::Neutral : UiTheme::Tone::Warning);
}

void RoiReferenceDialog::recompute() {
    const QSignalBlocker block(m_table);
    const int selected = m_table->currentRow() < 0 ? -1 : m_proposals[m_table->currentRow()].row;
    m_proposals.clear();
    const auto &ref = m_picker ? m_picker->positions() : *m_input.manualReference;
    const RoiReference::Options options{m_radius->value(), m_estimate->isChecked(), m_picker != nullptr,
                                        m_input.clip};
    const int scope = m_scope->currentData().toInt();
    const auto &rows = scope == SelectedRows ? m_input.selectedRows : m_input.rows;
    for (int d = 0; d < 2; ++d)
        if (scope < 0 || scope == d)
            m_proposals += RoiReference::suggest(d, m_input.sizes.value(d), m_input.current, ref,
                                                 rows, m_input.spots[d], options);
    m_table->clearContents();
    m_table->setRowCount(int(m_proposals.size()));
    int row = 0;
    for (int i = 0; i < m_proposals.size(); ++i) {
        const auto &p = m_proposals[i];
        if (p.row == selected)
            row = i;
        const QStringList fields{QString(),
                                 p.origin.label,
                                 p.spot.id ? QString::number(p.spot.id) : QString(),
                                 p.spot.center.x() >= 0 ? xy(p.spot.center) : QString(),
                                 p.spot.center.x() >= 0 ? QString::number(p.residual, 'f', 1) : QString(),
                                 p.issue.isEmpty() ? tr("建议采用") : p.issue};
        for (int j = 0; j < fields.size(); ++j) {
            auto item = new QTableWidgetItem(fields[j]);
            item->setToolTip(fields[j]);
            if (j == 0 && p.available())
                item->setCheckState(p.issue.isEmpty() && !m_unchecked.contains(p.row) ? Qt::Checked
                                                                                      : Qt::Unchecked);
            else
                item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
            if (j == 5)
                item->setForeground(p.issue.isEmpty() ? QColor("#176b35") : QColor("#996000"));
            m_table->setItem(i, j, item);
        }
    }
    if (!m_proposals.isEmpty()) {
        m_table->setCurrentCell(row, 1);
        m_table->scrollToItem(m_table->item(row, 1), QAbstractItemView::EnsureVisible);
    }
    updateCount();
    draw();
}

void RoiReferenceDialog::draw() {
    const int row = m_table->currentRow();
    m_scene->clear();
    if (row < 0 || row >= m_proposals.size()) {
        m_details->setText(tr("没有待处理的晶体。"));
        return;
    }
    const auto &active = m_proposals[row];
    const int d = int(active.row >= 60);
    const auto size = m_input.sizes[d];
    m_scene->setSceneRect(QRectF(QPointF(), size));
    auto image = m_input.images[d].convertToFormat(QImage::Format_RGB32);
    if (image.size() != size) {
        image = QImage(size, QImage::Format_RGB32);
        image.fill(QColor("#202630"));
        for (const auto &spot : m_input.spots[d])
            for (const auto &pixel : spot.mask)
                image.setPixelColor(pixel, QColor("#7798cf"));
    }
    const QColor green("#3aefa4"), yellow("#ffd166"), cyan("#14eaff");
    for (int i = 0; i < m_proposals.size(); ++i) {
        const auto &p = m_proposals[i];
        if (int(p.row >= 60) != d || p.origin.state != RoiState::Valid)
            continue;
        const bool checked = p.available() && m_table->item(i, 0)->checkState() == Qt::Checked;
        QPen guide(yellow, i == row ? 2. : 1., Qt::DashLine);
        guide.setCosmetic(true);
        if (i == row || !checked)
            m_scene->addRect(QRectF(p.origin.rect), guide);
        if (i == row && p.spot.center.x() >= 0) {
            const QPointF half(.5, .5);
            m_scene->addLine(QLineF(p.origin.center() + half, p.spot.center + half), guide);
            QPen marker(checked ? green : cyan, 2.);
            marker.setCosmetic(true);
            m_scene->addEllipse(QRectF(p.spot.center - QPointF(1.5, 1.5), QSizeF(4, 4)), marker);
        }
        if (!p.available() || (!checked && i != row))
            continue;
        QPen target(checked ? green : cyan, i == row ? 2.5 : 1.);
        target.setCosmetic(true);
        if (!m_picker || i == row)
            m_scene->addRect(QRectF(p.target.rect), target);
        for (const auto &pixel : p.target.mask)
            image.setPixelColor(pixel, target.color());
    }
    m_scene->addPixmap(QPixmap::fromImage(image))->setZValue(-1);
    m_details->setText(
        tr("%1 · %2 · 模组平移 (%3) px").arg(SpotRoiPlan::name(d), active.origin.label, xy(active.shift)));
    if (m_focus->isChecked() && !active.origin.rect.isEmpty()) {
        const auto area = active.origin.rect.united(active.target.rect).adjusted(-18, -18, 18, 18);
        m_view->resetZoom(QRectF(area).intersected(m_scene->sceneRect()));
    } else if (m_detector != d || m_focus->isChecked()) {
        m_view->resetZoom();
    }
    m_detector = d;
}
