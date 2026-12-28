#include "RoiDetectionDialog.h"
#include "RoiReferenceDialog.h"
#include "SpotMaskView.h"
#include "CrystalRoi.h"
#include "HdfFile.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include "roi/SpotWorker.h"
#include <QApplication>
#include <QBuffer>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProgressBar>
#include <QTimer>
#include <QMouseEvent>
#include <QPainter>
#include <QSet>
#include "Save.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>

namespace {
using WorkspacePaths::Kind;
using WorkspacePaths::Workflow;

QString packagedModel(const QString &name) {
    const QDir bin(QCoreApplication::applicationDirPath());
    auto path = bin.filePath("models/" + name);
#ifdef Q_OS_LINUX
    if (!QFileInfo::exists(path))
        path = bin.absoluteFilePath("../share/xri-tools/models/" + name);
#endif
    return path;
}

class SpotLabel final : public QGraphicsSimpleTextItem {
  public:
    explicit SpotLabel(int id) : QGraphicsSimpleTextItem(QString::number(id)) {
        setFlag(QGraphicsItem::ItemIgnoresTransformations);
        auto face = QApplication::font();
        face.setBold(true);
        face.setPixelSize(13);
        setFont(face);
        setBrush(Qt::white);
    }

    QRectF boundingRect() const override {
        return QGraphicsSimpleTextItem::boundingRect().adjusted(-3., -1., 3., 1.);
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(9, 21, 35, 201));
        painter->drawRoundedRect(boundingRect(), 3., 3.);
        painter->restore();
        QGraphicsSimpleTextItem::paint(painter, option, widget);
    }
};

// The labels have a constant screen size. A full set of crystal names is
// wider than the numeric ids, so place them in viewport pixels after a zoom.
void placeCrystalLabels(SpotMaskView *view, const QVector<QGraphicsSimpleTextItem *> &labels,
                        const QVector<QPointF> &centers) {
    const double scale = view->transform().m11();
    if (scale <= 0.)
        return;
    const auto area = view->sceneRect().size() * scale;
    QVector<QRectF> occupied;
    for (int i = 0; i < labels.size(); ++i) {
        auto *label = labels[i];
        auto font = label->font();
        font.setPixelSize(std::clamp(qRound(13 * scale), 10, 13));
        label->setFont(font);
        const auto bounds = label->boundingRect();
        const auto center = (centers[i] + QPointF(.5, .5)) * scale;
        const double w = bounds.width(), h = bounds.height();
        const double x = std::clamp(center.x() - w / 2, 0., std::max(0., area.width() - w));
        QRectF chosen;
        for (const double y : {center.y() + 5., center.y() - h - 5.}) {
            if (y < 0. || y + h > area.height())
                continue;
            const QRectF box(x, y, w, h);
            if (chosen.isEmpty())
                chosen = box;
            if (std::none_of(occupied.cbegin(), occupied.cend(), [&](const QRectF &r) { return r.intersects(box); })) {
                chosen = box;
                break;
            }
        }
        if (chosen.isEmpty())
            chosen = QRectF(x, center.y(), w, h);
        occupied.append(chosen);
        label->setPos((chosen.topLeft() - bounds.topLeft()) / scale);
    }
}
} // namespace

class RoiDetectionDialog::ResultPreview final : public QStackedWidget {
  public:
    explicit ResultPreview(QTableWidget *table) : table(table) {
        empty = new QLabel;
        empty->setWordWrap(true);
        empty->setAlignment(Qt::AlignCenter);
        addWidget(empty);
        page = new QWidget;
        auto layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        auto actions = new QHBoxLayout;
        auto full = new QPushButton(RoiDetectionDialog::tr("全图"));
        full->setObjectName("SpotRoiFitAll");
        fitSpots = new QPushButton(RoiDetectionDialog::tr("光斑区域"));
        fitSpots->setObjectName("SpotRoiFitSpots");
        dimensions = new QLabel;
        actions->addWidget(full);
        actions->addWidget(fitSpots);
        actions->addStretch();
        actions->addWidget(dimensions);
        layout->addLayout(actions);
        scene = new QGraphicsScene(this);
        view = new SpotMaskView(scene);
        view->setObjectName("SpotRoiPreview");
        view->setToolTip(RoiDetectionDialog::tr("滚轮缩放，拖动平移。点击光斑或编号可定位表格中的测量值。"));
        view->setBackgroundBrush(QColor(22, 28, 36));
        layout->addWidget(view, 1);
        addWidget(page);
        setMinimumWidth(290);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        view->pick = [this](QPoint p, QGraphicsItem *item) {
            const auto index = item ? item->data(0) : QVariant{};
            if (index.isValid()) {
                this->table->selectRow(index.toInt());
                return;
            }
            // Test the actual mask runs, not overlapping bounding rectangles.
            const int pixel = p.y() * int(scene->width()) + p.x();
            for (int i = 0; i < boxes.size(); ++i) {
                if (!boxes[i].contains(p))
                    continue;
                for (const auto &value : runs[i]) {
                    const auto run = value.toArray();
                    if (run[0].toInt() > pixel)
                        break;
                    if (pixel - run[0].toInt() < run[1].toInt()) {
                        this->table->selectRow(i);
                        return;
                    }
                }
            }
        };
        connect(full, &QPushButton::clicked, this, [this] { view->resetZoom(); });
        connect(fitSpots, &QPushButton::clicked, this, [this] { view->resetZoom(extent); });
        connect(table, &QTableWidget::itemSelectionChanged, this, [this] {
            if (!selection)
                return;
            const auto rows = this->table->selectionModel()->selectedRows();
            const int row = rows.isEmpty() ? -1 : rows.first().row();
            selection->hide();
            if (row >= 0 && row < boxes.size()) {
                selection->setRect(QRectF(boxes[row]).adjusted(-1., -1., 1., 1.));
                selection->show();
                view->ensureVisible(selection, 8, 8);
            }
            for (int i = 0; i < labels.size(); ++i)
                labels[i]->setBrush(i == row ? QColor(255, 218, 100) : Qt::white);
        });
        clear();
    }

    void clear() { setText(RoiDetectionDialog::tr("选择探测器和帧范围后运行识别。")); }

    void setText(const QString &text) {
        selection = nullptr;
        boxes.clear();
        runs.clear();
        labels.clear();
        scene->clear();
        empty->setText(text);
        setCurrentWidget(empty);
    }

    void display(const QPixmap &overlay, const QJsonArray &spots) {
        clear();
        scene->setSceneRect(QRectF(overlay.rect()));
        scene->addPixmap(overlay);
        QRect bounds;
        for (const auto &value : spots) {
            const auto spot = value.toObject();
            const auto box = spot["bbox_xyxy"].toArray();
            const QRect rect(box[0].toInt(), box[1].toInt(), box[2].toInt() - box[0].toInt(),
                             box[3].toInt() - box[1].toInt());
            bounds |= rect;
            auto label = new SpotLabel(spot["id"].toInt());
            label->setData(0, int(boxes.size()));
            label->setZValue(2.);
            label->setPos(rect.right() + 2 < overlay.width() - 14 ? rect.right() + 2 : std::max(0, rect.left() - 12),
                          std::min(rect.top(), std::max(0, overlay.height() - 14)));
            scene->addItem(label);
            labels.append(label);
            boxes.append(rect);
            runs.append(spot["mask_runs"].toArray());
        }
        QPen pen(QColor(255, 210, 77), 2.);
        pen.setCosmetic(true);
        selection = scene->addRect({}, pen);
        selection->hide();
        dimensions->setText(QStringLiteral("%1 × %2 px").arg(overlay.width()).arg(overlay.height()));
        fitSpots->setEnabled(!bounds.isEmpty());
        const int padding = std::max(16, std::max(bounds.width(), bounds.height()) / 10);
        const int dx = std::max(padding, (128 - bounds.width()) / 2);
        const int dy = std::max(padding, (128 - bounds.height()) / 2);
        extent = bounds.isEmpty() ? scene->sceneRect() :
            QRectF(bounds.adjusted(-dx, -dy, dx, dy).intersected(overlay.rect()));
        setCurrentWidget(page);
        view->resetZoom(extent);
    }

  private:
    QTableWidget *table;
    QLabel *empty, *dimensions;
    QWidget *page;
    QPushButton *fitSpots;
    QGraphicsScene *scene;
    SpotMaskView *view;
    QGraphicsRectItem *selection = nullptr;
    QVector<QRect> boxes;
    QVector<QJsonArray> runs;
    QVector<SpotLabel *> labels;
    QRectF extent;
};

RoiDetectionDialog::RoiDetectionDialog(const QString &source, QWidget *parent)
    : QWidget(parent), m_browserSource(SpotRoiPlan::scanPath(source)), m_source(m_browserSource) {
    setObjectName("AutomaticRoiWorkspace");
    setWindowTitle(tr("自动识别光斑 ROI"));
    resize(1150, 680);
    m_pages = new QStackedWidget;
    auto root = new QVBoxLayout(this);
    WorkflowUi::compact(root);
    auto header = new QHBoxLayout;
    m_detector = new QComboBox;
    m_detector->setObjectName("SpotRoiDetector");
    m_detector->setAccessibleName(tr("探测器"));
    m_counts = new QLabel;
    m_counts->setObjectName("SpotRoiConfirmed");
    m_progress = new QProgressBar;
    m_progress->setObjectName("SpotRoiProgress");
    m_progress->setRange(0, 75);
    m_progress->setFormat(tr("已确认 %v / %m"));
    m_progress->setMinimumWidth(120);
    m_progress->setMaximumWidth(280);
    m_progress->setAlignment(Qt::AlignCenter);
    m_save = WorkflowUi::button("save", tr("保存通用 ROI…"), UiTheme::Tone::Ready);
    m_save->setObjectName("SaveMatchedSpotRois");
    m_use = WorkflowUi::button("chart-line", tr("用于谱学"));
    m_use->setObjectName("UseMatchedSpotRois");
    header->addWidget(m_detector);
    header->addSpacing(6);
    header->addWidget(m_counts);
    header->addWidget(m_progress, 1);
    header->addStretch();
    header->addWidget(m_save);
    header->addWidget(m_use);
    root->addLayout(header);
    m_issue = new QLabel;
    m_issue->setObjectName("SpotRoiReadiness");
    m_issue->setWordWrap(true);
    root->addWidget(m_issue);
    root->addWidget(m_pages, 1);
    m_detection = new QWidget;
    m_pages->addWidget(m_detection);
    auto layout = new QVBoxLayout(m_detection);
    layout->setContentsMargins(0, 0, 0, 0);
    m_parameters = new QWidget;
    auto parameters = new QVBoxLayout(m_parameters);
    parameters->setContentsMargins(0, 0, 0, 0);
    parameters->setSpacing(layout->spacing());
    auto sourceForm = new QFormLayout;
    parameters->addLayout(sourceForm);
    auto modelSettings = new QWidget;
    auto modelForm = new QFormLayout(modelSettings);
    WorkflowUi::compact(modelForm);
    auto modelRow = new QHBoxLayout;
    m_nativeModel = new QLineEdit(packagedModel("roi-maskrcnn.safetensors"));
    m_nativeModel->setObjectName("SpotRoiNativeModel");
    auto browse = new QPushButton(tr("浏览…"));
    modelRow->addWidget(m_nativeModel, 1);
    modelRow->addWidget(browse);
    modelForm->addRow(tr("模型权重"), modelRow);
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(this, tr("模型权重"), m_nativeModel->text(),
                                                       tr("XRI Mask R-CNN (*.safetensors)"));
        if (!file.isEmpty())
            m_nativeModel->setText(file);
    });
    auto choices = new QHBoxLayout;
    m_mode = new QComboBox;
    m_mode->setObjectName("SpotRoiFrameMode");
    m_mode->addItems({tr("全部帧叠加"), tr("单帧")});
    m_frame = new QSpinBox;
    m_frame->setObjectName("SpotRoiFrame");
    m_frame->setEnabled(false);
    m_score = new QDoubleSpinBox;
    m_maskThreshold = new QDoubleSpinBox;
    m_score->setObjectName("SpotRoiScore");
    m_maskThreshold->setObjectName("SpotRoiMaskThreshold");
    for (auto *box : {m_score, m_maskThreshold}) {
        box->setRange(.01, 1.);
        box->setSingleStep(.05);
    }
    m_score->setValue(.55);
    m_maskThreshold->setValue(.50);
    choices->addWidget(m_mode);
    choices->addWidget(new QLabel(tr("帧")));
    choices->addWidget(m_frame);
    m_input = new QComboBox;
    m_input->setObjectName("SpotRoiInput");
    m_input->setAccessibleName(tr("当前探测器的识别输入"));
    m_input->setMinimumContentsLength(15);
    m_input->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_input->addItems({tr("原始计数"), tr("去空气散射 · 自学习"), tr("去空气散射 · 选训练扫描…")});
    choices->addWidget(m_input);
    connect(m_input, &QComboBox::activated, this, [this](int index) {
        const int d = detector();
        if (d < 0 || isBusy())
            return;
        if (index == 2) {
            const auto path = QFileDialog::getOpenFileName(
                this, tr("选择移动样品训练扫描"), QFileInfo(m_source).absolutePath(),
                tr("扫描文件 (*.nxs *.h5 *.hdf5)"));
            if (path.isEmpty()) {
                updateDetectionInput();
                return;
            }
            m_training[d] = path;
        } else if (index <= 1) {
            m_training[d].clear();
        }
        m_useAir[d] = index != 0;
        updateDetectionInput();
        emit edited();
    });
    choices->addStretch();
    auto backend = new QLabel(tr("Mask R-CNN · C++ / CPU"));
    backend->setObjectName("SpotRoiBackend");
    choices->addWidget(backend);
    sourceForm->addRow(tr("识别范围"), choices);
    auto thresholds = new QHBoxLayout;
    thresholds->addWidget(m_score);
    thresholds->addWidget(new QLabel(tr("掩膜阈值")));
    thresholds->addWidget(m_maskThreshold);
    thresholds->addStretch();
    modelForm->addRow(tr("置信度"), thresholds);
    const bool needsModel = !QFileInfo(m_nativeModel->text()).isFile();
    auto settings = WorkflowUi::disclosure(tr("识别参数"), modelSettings, needsModel);
    settings->findChild<QToolButton *>(QString{}, Qt::FindDirectChildrenOnly)->setObjectName("SpotRoiSettings");
    parameters->addWidget(settings);
    layout->addWidget(m_parameters);
    auto display = new QSplitter(Qt::Horizontal);
    display->setChildrenCollapsible(false);
    auto previewGroup = new QGroupBox(tr("探测器图像"));
    auto previewLayout = new QVBoxLayout(previewGroup);
    WorkflowUi::compact(previewLayout);
    m_table = new QTableWidget(0, 10);
    m_preview = new ResultPreview(m_table);
    previewLayout->addWidget(m_preview);
    display->addWidget(previewGroup);
    m_table->setObjectName("SpotRoiResults");
    m_table->setHorizontalHeaderLabels({tr("编号"), tr("置信度"), tr("X 质心"), tr("Y 质心"), tr("掩膜像素"),
                                        tr("原始积分"), tr("净积分"), tr("长轴 / px"), tr("短轴 / px"),
                                        tr("角度 / °")});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->verticalHeader()->hide();
    auto resultsGroup = new QGroupBox(tr("识别结果"));
    auto resultsLayout = new QVBoxLayout(resultsGroup);
    WorkflowUi::compact(resultsLayout);
    resultsLayout->addWidget(m_table);
    display->addWidget(resultsGroup);
    display->setSizes({560, 665});
    display->setStretchFactor(0, 1);
    display->setStretchFactor(1, 1);
    layout->addWidget(display, 1);
    auto actions = new QHBoxLayout;
    m_run = WorkflowUi::button("play", tr("识别当前探测器"));
    m_run->setObjectName("RunSpotRoiDetection");
    m_runBoth = WorkflowUi::button("play", tr("识别两台探测器"), UiTheme::Tone::Ready);
    m_runBoth->setObjectName("RunBothSpotRoiDetectors");
    m_cancel = WorkflowUi::button("square", tr("取消识别"), UiTheme::Tone::Stop);
    m_cancel->setObjectName("CancelSpotRoiDetection");
    m_matchCurrent = WorkflowUi::button("check", tr("匹配晶体"));
    m_matchCurrent->setObjectName("MatchCurrentSpotRois");
    actions->addWidget(m_runBoth);
    actions->addWidget(m_run);
    actions->addWidget(m_cancel);
    actions->addStretch();
    actions->addWidget(m_matchCurrent);
    layout->addLayout(actions);

    auto footer = new QHBoxLayout;
    m_matchSaved = WorkflowUi::button("folder-open", tr("载入光斑结果…"));
    m_matchSaved->setObjectName("MatchSavedSpotRois");
    m_matchSaved->setToolTip(tr("可同时选择同一扫描的两份旧识别结果。"));
    m_load = WorkflowUi::button("folder-open", tr("合并已有 ROI…"));
    m_load->setObjectName("LoadSpotRoiBaseline");
    m_load->setToolTip(tr("可选择一份或多份兼容的 ROI 方案，补齐未设置的晶体。"));
    m_matchReference = WorkflowUi::button("crosshair", tr("参考粗配对…"));
    m_matchReference->setObjectName("MatchReferenceSpotRois");
    m_matchReference->setToolTip(tr("按参考位置给未设置晶体推荐识别掩膜。先预览，再应用。"));
    m_message = new QLabel;
    m_message->setObjectName("SpotRoiStatus");
    m_message->setWordWrap(true);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    footer->addWidget(m_matchSaved);
    footer->addWidget(m_load);
    footer->addWidget(m_matchReference);
    footer->addWidget(m_message, 1);
    root->addLayout(footer);
    connect(m_detector, &QComboBox::currentIndexChanged, this, &RoiDetectionDialog::changeDetector);
    connect(m_mode, &QComboBox::currentIndexChanged, this, [this] { updateFrameRange(); });
    connect(m_frame, &QSpinBox::valueChanged, this, [this] { updateFrameRange(); });
    connect(m_run, &QPushButton::clicked, this, [this] { run(false); });
    connect(m_runBoth, &QPushButton::clicked, this, [this] { run(true); });
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_cancelled = true;
        m_queue.clear();
        if (m_process.state() != QProcess::NotRunning)
            m_process.kill();
    });
    connect(m_save, &QPushButton::clicked, this, &RoiDetectionDialog::savePlan);
    connect(m_use, &QPushButton::clicked, this, [this] {
        const auto path = savedScheme(m_source);
        if (path.isEmpty()) {
            UiTheme::setStatus(m_message, tr("请先保存当前通用 ROI。"), UiTheme::Tone::Warning);
            updateProgress();
            return;
        }
        emit spectroscopyRequested(m_source, path);
    });
    connect(m_matchSaved, &QPushButton::clicked, this, &RoiDetectionDialog::loadReports);
    connect(m_load, &QPushButton::clicked, this, &RoiDetectionDialog::loadSchemes);
    connect(m_matchReference, &QPushButton::clicked, this, &RoiDetectionDialog::matchReference);
    connect(m_matchCurrent, &QPushButton::clicked, this, &RoiDetectionDialog::showReview);
    connect(&m_process, &QProcess::finished, this, &RoiDetectionDialog::completed);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finishRun(tr("无法启动 C++ 识别程序。请检查便携包是否解压完整。%1").arg(m_process.errorString()), true);
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_process.canReadLine()) {
            const auto line = QString::fromUtf8(m_process.readLine()).trimmed();
            if (line.startsWith("Tiles "))
                UiTheme::setStatus(m_message, tr("%1 · 识别光斑 · 图块 %2")
                                   .arg(SpotRoiPlan::name(m_runningDetector), line.mid(6)), UiTheme::Tone::Ready);
        }
    });
    inspectSource();
}

RoiDetectionDialog::~RoiDetectionDialog() {
    disconnect(&m_process, nullptr, this, nullptr);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

void RoiDetectionDialog::setBrowserSource(const QString &source) {
    m_browserSource = SpotRoiPlan::scanPath(source);
    syncBrowserSource();
}

bool RoiDetectionDialog::reviewing() const {
    return m_pages->currentWidget() != m_detection;
}

void RoiDetectionDialog::removeReview() {
    if (!reviewing())
        return;
    auto *review = m_pages->currentWidget();
    m_pages->setCurrentWidget(m_detection);
    m_pages->removeWidget(review);
    disconnect(this, nullptr, review, nullptr);
    review->setParent(nullptr);
    review->deleteLater();
}

void RoiDetectionDialog::returnToDetection() {
    if (!reviewing())
        return;
    removeReview();
    if (!syncBrowserSource()) {
        displayDetection();
        emit contextChanged();
    }
}

bool RoiDetectionDialog::syncBrowserSource() {
    if (m_source == m_browserSource || isBusy() || reviewing())
        return false;
    rememberDraft();
    m_source = m_browserSource;
    inspectSource();
    emit contextChanged();
    return true;
}

int RoiDetectionDialog::detector() const {
    return SpotRoiPlan::index(m_detector->currentText());
}

void RoiDetectionDialog::inspectSource() {
    const auto last = m_detector->currentText();
    QVector<QSize> sizes(2, QSize(0, 0));
    const QSignalBlocker blocked(m_detector);
    m_detector->clear();
    m_overlays = {};
    m_previewPng = {};
    m_useAir = {};
    m_training = {};
    m_savedPath.clear();
    if (QFileInfo(m_source).isFile()) {
        for (int i = 0; i < 2; ++i) {
            const auto name = SpotRoiPlan::name(i);
            try {
                const auto dims = HdfFile::inspect(m_source, "/entry/data/" + name).dims;
                if (dims.size() == 3 && dims[0] > 0 && dims[0] <= INT_MAX &&
                    dims[1] > 0 && dims[1] <= 4096 && dims[2] > 0 && dims[2] <= 4096) {
                    m_detector->addItem(name, int(dims[0]));
                    sizes[i] = QSize(int(dims[2]), int(dims[1]));
                }
            } catch (const std::exception &) {
                // Single-detector scans remain usable for inspection, never as a complete pair.
            }
        }
    }
    m_plan = SpotRoiPlan(m_source, sizes);
    m_detector->setCurrentIndex(std::max(0, m_detector->findText(last)));
    m_frame->setValue(0);
    restoreCurrentDraft();
}

QJsonObject RoiDetectionDialog::currentDraft() const {
    if (m_plan.empty() || m_source.isEmpty())
        return {};
    auto entry = m_plan.draft();
    // Keep the input view with the project so manual completion remains
    // possible even if a detector returned no candidates.
    QJsonObject previews;
    for (int d = 0; d < 2; ++d)
        if (!m_previewPng[d].isEmpty())
            previews[SpotRoiPlan::name(d)] = QString::fromLatin1(m_previewPng[d].toBase64());
    if (!previews.isEmpty())
        entry["previews"] = previews;
    entry["detector"] = m_detector->currentText();
    entry["reviewing"] = reviewing();
    entry["frame"] = m_mode->currentIndex() == 1 ? m_frame->value() : -1;
    entry["score"] = m_score->value();
    entry["threshold"] = m_maskThreshold->value();
    QJsonObject air;
    for (int d = 0; d < 2; ++d)
        if (m_useAir[d])
            air[SpotRoiPlan::name(d)] = QJsonObject{{"source_path", m_training[d]}};
    if (!air.isEmpty())
        entry["air_inputs"] = air;
    if (!m_savedPath.isEmpty())
        entry["scheme_path"] = m_savedPath;
    return entry;
}

void RoiDetectionDialog::rememberDraft() {
    const auto entry = currentDraft();
    if (!entry.isEmpty())
        m_drafts.insert(m_source, entry);
}

QJsonArray RoiDetectionDialog::sampleState() const {
    auto entries = m_drafts;
    const auto current = currentDraft();
    if (!current.isEmpty())
        entries.insert(m_source, current);
    QJsonArray result;
    for (const auto &entry : std::as_const(entries))
        result.append(entry);
    return result;
}

void RoiDetectionDialog::restoreSampleState(const QJsonArray &entries) {
    m_drafts.clear();
    for (const auto &value : entries) {
        const auto entry = value.toObject();
        const auto key = SpotRoiPlan::scanPath(entry["scan_path"].toString());
        if (!key.isEmpty())
            m_drafts.insert(key, entry);
    }
    restoreCurrentDraft();
}

void RoiDetectionDialog::restoreCurrentDraft() {
    const auto entry = m_drafts.value(m_source);
    QString error;
    const bool restored = !entry.isEmpty() && m_plan.restoreDraft(entry, error);
    if (restored) {
        m_drafts.remove(m_source);
        const auto previews = entry["previews"].toObject();
        for (int d = 0; d < 2; ++d) {
            const auto text = previews[SpotRoiPlan::name(d)].toString();
            if (text.isEmpty() || text.size() > 32 * 1024 * 1024 || m_plan.detection(d).report.isEmpty())
                continue;
            auto bytes = QByteArray::fromBase64(text.toLatin1());
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer, "PNG");
            if (reader.size() == m_plan.size(d)) {
                const auto image = reader.read();
                if (!image.isNull() && image.size() == m_plan.size(d)) {
                    m_overlays[d] = QPixmap::fromImage(image);
                    m_previewPng[d] = bytes;
                }
            }
        }
        const QSignalBlocker blocked(m_detector);
        m_detector->setCurrentText(entry["detector"].toString());
        m_savedPath = entry["scheme_path"].toString();
        const int frame = entry["frame"].toInt(-1);
        m_mode->setCurrentIndex(frame < 0 ? 0 : 1);
        updateFrameRange();
        m_frame->setValue(std::max(0, frame));
        m_score->setValue(entry["score"].toDouble(.55));
        m_maskThreshold->setValue(entry["threshold"].toDouble(.50));
        const auto air = entry["air_inputs"].toObject();
        for (int d = 0; d < 2; ++d) {
            m_useAir[d] = air.contains(SpotRoiPlan::name(d));
            m_training[d] = air[SpotRoiPlan::name(d)].toObject()["source_path"].toString();
        }
    }
    updateDetectionInput();
    updateFrameRange();
    setRunning(false);
    displayDetection();
    if (restored && entry["reviewing"].toBool())
        showReview();
    else if (!error.isEmpty())
        UiTheme::setStatus(m_message, error, UiTheme::Tone::Error);
}

QString RoiDetectionDialog::savedScheme(const QString &scan) const {
    if (m_savedPath.isEmpty() || scan.isEmpty() || SpotRoiPlan::scanPath(scan) != m_source)
        return {};
    // A relocated project updates its scan path. Only the provenance path in
    // the standalone file can differ, never the assignments or detector sizes.
    QFile saved(m_savedPath);
    QString error;
    const auto bytes = m_plan.analysisPlan(error);
    if (bytes.isEmpty() || !saved.open(QIODevice::ReadOnly) || saved.size() > bytes.size() + 1024 * 1024)
        return {};
    auto expected = QJsonDocument::fromJson(bytes).object();
    auto actual = QJsonDocument::fromJson(saved.readAll()).object();
    expected.remove("source");
    actual.remove("source");
    if (actual != expected)
        return {};
    return m_savedPath;
}

void RoiDetectionDialog::updateFrameRange() {
    m_frame->setMaximum(std::max(0, m_detector->currentData().toInt() - 1));
    m_frame->setEnabled(m_mode->currentIndex() == 1 && m_detector->count() > 0);
    m_runBoth->setEnabled(!isBusy() && m_detector->count() == 2 &&
                          (m_mode->currentIndex() == 0 ||
                           m_frame->value() < std::min(m_detector->itemData(0).toInt(), m_detector->itemData(1).toInt())));
}

void RoiDetectionDialog::updateDetectionInput() {
    const int d = detector();
    const QSignalBlocker blocker(m_input);
    if (m_input->count() > 3)
        m_input->removeItem(3);
    const bool ml = d >= 0 && m_useAir[d];
    const auto path = ml ? m_training[d] : QString{};
    if (!path.isEmpty())
        m_input->addItem(tr("去空气散射 · %1").arg(QFileInfo(path).completeBaseName().section('_', 0, 0)));
    m_input->setCurrentIndex(!ml ? 0 : path.isEmpty() ? 1 : 3);
    m_input->setEnabled(d >= 0);
    m_input->setToolTip(tr("只影响当前探测器的下一次识别。机器学习从光斑外估计本底，可另选相同几何的移动样品扫描。") +
                        (path.isEmpty() ? QString{} : "\n" + QDir::toNativeSeparators(path)));
}

void RoiDetectionDialog::changeDetector() {
    const bool matching = reviewing();
    removeReview();
    updateDetectionInput();
    updateFrameRange();
    displayDetection();
    if (matching)
        showReview();
}

void RoiDetectionDialog::setRunning(bool running) {
    m_running = running;
    m_parameters->setEnabled(!running);
    m_detector->setEnabled(!running && m_detector->count() > 0);
    m_run->setEnabled(!running && m_detector->count() > 0);
    m_cancel->setEnabled(running);
    m_cancel->setVisible(running);
    m_matchSaved->setEnabled(!running && m_detector->count() > 0);
    m_load->setEnabled(!running && m_detector->count() > 0);
    updateFrameRange();
    updateProgress();
}

void RoiDetectionDialog::markEdited() {
    m_savedPath.clear();
    updateProgress();
    emit edited();
}

void RoiDetectionDialog::updateProgress() {
    const auto p = m_plan.progress();
    const int d = detector();
    m_progress->setValue(75 - p.pending);
    m_counts->setText(tr("LAMBDA %1/60   ·   MINIPIX %2/15").arg(p.confirmed[0]).arg(p.confirmed[1]));
    const auto counts = tr("有效 %1 · 失效 %2").arg(p.valid).arg(75 - p.pending - p.valid);
    const auto hint = p.ready() ? tr("可以保存一份通用 ROI，供谱学、成像和 IXS 使用。") : p.issue;
    UiTheme::setStatus(m_issue, counts + "   ·   " + hint, p.conflict >= 0 ? UiTheme::Tone::Error
                                                   : p.ready() ? UiTheme::Tone::Ready : UiTheme::Tone::Neutral);
    m_save->setEnabled(!isBusy() && p.ready());
    m_save->setToolTip(hint);
    m_use->setVisible(!m_savedPath.isEmpty() && p.ready() &&
                      HdfFile::formatFromFileName(m_source) != ScanFormat::GridScan);
    m_use->setEnabled(!isBusy() && QFileInfo(m_savedPath).isFile());
    m_matchCurrent->setEnabled(!isBusy() && d >= 0 &&
                              (!m_plan.detection(d).report.isEmpty() || m_plan.hasAssignments()));
    bool canMatch = false;
    for (int i = 0; i < 2; ++i)
        canMatch |= !m_plan.detection(i).masks.isEmpty() && p.confirmed[i] < SpotRoiPlan::count(i);
    m_matchReference->setEnabled(!isBusy() && canMatch);
}

void RoiDetectionDialog::run(bool both) {
    if (isBusy() || detector() < 0 || (both && !m_runBoth->isEnabled()))
        return;
    const auto program = SpotWorker::program();
    const auto weights = m_nativeModel->text().trimmed();
    if (!QFileInfo(program).isFile()) {
        UiTheme::setStatus(m_message, tr("未找到 XRISpot，请完整解压 C++ 便携包。"), UiTheme::Tone::Error);
        return;
    }
    if (!QFileInfo(weights).isFile() || !weights.endsWith(".safetensors", Qt::CaseInsensitive)) {
        UiTheme::setStatus(m_message, tr("请在识别参数中选择 XRI 的 .safetensors 权重。"), UiTheme::Tone::Warning);
        return;
    }
    m_resumeReview = reviewing();
    removeReview();
    if (m_resumeReview)
        emit contextChanged();
    m_queue = {detector()};
    if (both)
        m_queue.append(1 - detector());
    m_cancelled = false;
    setRunning(true);
    startWorker();
}

void RoiDetectionDialog::startWorker() {
    if (m_cancelled || m_source != m_browserSource) {
        finishRun(tr("识别已取消。"));
        return;
    }
    m_runningDetector = m_queue.takeFirst();
    const auto name = SpotRoiPlan::name(m_runningDetector);
    const auto weights = m_nativeModel->text().trimmed();
    m_work = std::make_unique<FileCommit::ScratchDirectory>();
    if (!m_work->isValid()) {
        finishRun(tr("无法建立识别工作目录。"), true);
        return;
    }
    QStringList args;
    args << "infer" << "--overlay-only" << "--file" << QFileInfo(m_source).absoluteFilePath() << "--detector" << name
         << "--frame" << QString::number(m_mode->currentIndex() == 0 ? -1 : m_frame->value())
         << "--weights" << QFileInfo(weights).absoluteFilePath() << "--score" << QString::number(m_score->value())
         << "--mask-threshold" << QString::number(m_maskThreshold->value())
         << "--output" << m_work->filePath("spots.json") << "--preview" << m_work->filePath("spots.png");
    if (m_useAir[m_runningDetector]) {
        args << "--air-ml";
        if (!m_training[m_runningDetector].isEmpty())
            args << "--air-grid" << QFileInfo(m_training[m_runningDetector]).absoluteFilePath();
    }
    m_table->setRowCount(0);
    m_preview->setText((m_useAir[m_runningDetector] ? tr("%1 · 正在去空气散射并生成掩膜…")
                                                   : tr("%1 · 正在生成掩膜…")).arg(name));
    UiTheme::setStatus(m_message, tr("%1 · 正在启动识别…").arg(name), UiTheme::Tone::Ready);
    m_process.setWorkingDirectory(m_work->path());
    SpotWorker::start(m_process, args);
}

void RoiDetectionDialog::completed(int code, QProcess::ExitStatus status) {
    if (m_cancelled) {
        finishRun(tr("识别已取消。"));
        return;
    }
    if (code != 0 || status != QProcess::NormalExit) {
        auto detail = QString::fromUtf8(m_process.readAllStandardError()).trimmed().section('\n', -1).left(350);
        if (detail.isEmpty())
            detail = tr("请检查 C++ 运行库和模型是否完整（退出码 %1）。").arg(code);
        finishRun(tr("%1 识别失败。%2").arg(SpotRoiPlan::name(m_runningDetector), detail), true);
        return;
    }
    QFile file(m_work->filePath("spots.json"));
    QFile imageFile(m_work->filePath("spots.png"));
    const auto png = imageFile.open(QIODevice::ReadOnly) ? imageFile.readAll() : QByteArray{};
    imageFile.close();
    QPixmap preview;
    preview.loadFromData(png, "PNG");
    const auto bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    file.close(); // Release the Windows handle before finishRun removes the scratch directory.
    const auto object = QJsonDocument::fromJson(bytes).object();
    QString error;
    if (preview.isNull() || preview.size() != m_plan.size(m_runningDetector) ||
        object["detector"] != SpotRoiPlan::name(m_runningDetector) ||
        m_plan.acceptReport(object, error) != m_runningDetector) {
        finishRun(error.isEmpty() ? tr("无法读取识别结果。") : error, true);
        return;
    }
    // Commit a detector only once its full report is verified. Cancelling the
    // second worker must leave the first result and all confirmed masks intact.
    m_overlays[m_runningDetector] = std::move(preview);
    m_previewPng[m_runningDetector] = png;
    emit edited();
    if (!m_queue.isEmpty()) {
        QTimer::singleShot(0, this, &RoiDetectionDialog::startWorker);
        return;
    }
    finishRun();
}

void RoiDetectionDialog::finishRun(const QString &message, bool error) {
    m_queue.clear();
    m_work.reset();
    setRunning(false);
    if (syncBrowserSource())
        return;
    displayDetection();
    if (m_resumeReview)
        showReview();
    if (!message.isEmpty())
        UiTheme::setStatus(m_message, message, error ? UiTheme::Tone::Error : UiTheme::Tone::Warning);
}

void RoiDetectionDialog::displayDetection() {
    m_table->setRowCount(0);
    m_preview->clear();
    updateProgress();
    const int d = detector();
    if (d < 0) {
        UiTheme::setStatus(m_message, tr("请选择含 LAMBDA 或 MINIPIX 数据的文件。"));
        return;
    }
    const auto &result = m_plan.detection(d);
    const auto &object = result.report;
    if (object.isEmpty()) {
        UiTheme::setStatus(m_message, QFileInfo(m_source).fileName());
        return;
    }
    auto spots = object.value("spots").toArray();
    // Recreate the mask overlay from project data, including older reports
    // without a preview image or bounding boxes.
    if (m_overlays[d].isNull()) {
        QImage maskImage(m_plan.size(d), QImage::Format_RGB32);
        maskImage.fill(QColor(31, 35, 43));
        for (int i = 0; i < spots.size(); ++i) {
            QRect bounds;
            for (const auto &point : result.masks[i]) {
                bounds |= QRect(point, QSize(1, 1));
                maskImage.setPixelColor(point, QColor::fromHsv((210 + 97 * i) % 360, 158, 244));
            }
            auto row = spots[i].toObject();
            row["bbox_xyxy"] = QJsonArray{bounds.left(), bounds.top(), bounds.right() + 1, bounds.bottom() + 1};
            spots[i] = row;
        }
        m_preview->display(QPixmap::fromImage(maskImage), spots);
    } else {
        m_preview->display(m_overlays[d], spots);
    }
    m_table->setRowCount(int(spots.size()));
    for (int row = 0; row < spots.size(); ++row) {
        const auto spot = spots.at(row).toObject();
        const auto center = spot.value("centroid_xy").toArray();
        const double values[] = {spot.value("id").toDouble(),
                                 spot.value("score").toDouble(),
                                 center[0].toDouble(),
                                 center[1].toDouble(),
                                 spot.value("mask_area").toDouble(),
                                 spot.value("integrated_counts").toDouble(),
                                 spot.value("net_counts").toDouble(),
                                 spot.value("ellipse_major_px").toDouble(),
                                 spot.value("ellipse_minor_px").toDouble(),
                                 spot.value("ellipse_angle_deg").toDouble()};
        for (int col = 0; col < 10; ++col) {
            const QString text = col == 1 ? QString::number(values[col], 'f', 4)
                                 : (col == 2 || col == 3 || col >= 7) ? QString::number(values[col], 'f', 2)
                                                                     : QString::number(values[col], 'g', 8);
            auto item = new QTableWidgetItem(text);
            item->setToolTip(QString::number(values[col], 'g', 17));
            item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_table->setItem(row, col, item);
        }
    }
    const int frame = object.value("frame").toInt(-1);
    UiTheme::setStatus(m_message, tr("%1 · %2 · 识别到 %3 个光斑")
                                     .arg(object.value("detector").toString(),
                                          frame < 0 ? tr("全部帧求和") : tr("第 %1 帧").arg(frame))
                                     .arg(spots.size()));
    const auto air = object["air_correction"].toObject();
    if (!air.isEmpty()) {
        auto text = m_message->text() + tr(" · 增强定位，净图积分");
        if (air.contains("training_source"))
            text += tr(" · %1 帧采用训练扫描").arg(air["grid_matched_frames"].toInt());
        if (air["suspected_clipped_readings"].toDouble() > 0.)
            text += tr(" · 有疑似截顶");
        m_message->setText(text);
    }
    const auto &other = m_plan.detection(1 - d);
    if (!other.report.isEmpty())
        m_message->setText(m_message->text() + tr("   ·   %1 已识别 %2 个").arg(SpotRoiPlan::name(1 - d)).arg(other.ids.size()));
}

void RoiDetectionDialog::loadReports() {
    const auto files = QFileDialog::getOpenFileNames(this, tr("载入自动识别结果"),
                                                      WorkspacePaths::directory(Workflow::Roi, Kind::Result),
                                                      tr("JSON (*.json)"));
    if (files.isEmpty())
        return;
    auto next = m_plan;
    QSet<int> seen;
    int first = -1;
    for (const auto &path : files) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            UiTheme::setStatus(m_message, tr("无法读取识别结果。%1").arg(file.errorString()), UiTheme::Tone::Error);
            return;
        }
        QString error;
        const int d = next.acceptReport(QJsonDocument::fromJson(file.readAll()).object(), error);
        if (d < 0 || seen.contains(d)) {
            UiTheme::setStatus(m_message, d < 0 ? error : tr("每台探测器请选择一份光斑结果。"), UiTheme::Tone::Error);
            return;
        }
        if (first < 0)
            first = d;
        seen.insert(d);
    }
    m_plan = std::move(next);
    for (const int d : seen) {
        m_overlays[d] = {};
        m_previewPng[d].clear();
    }
    removeReview();
    {
        const QSignalBlocker blocked(m_detector);
        m_detector->setCurrentText(SpotRoiPlan::name(first));
    }
    updateDetectionInput();
    updateFrameRange();
    displayDetection();
    showReview();
    emit edited();
}

void RoiDetectionDialog::matchReference() {
    if (isBusy())
        return;
    RoiReferenceDialog::Input input;
    input.current = m_plan.rois();
    input.source = m_source;
    input.referencePath = m_referencePath;
    for (int d = 0; d < 2; ++d) {
        input.sizes.append(m_plan.size(d));
        const auto &detection = m_plan.detection(d);
        if (detection.masks.isEmpty())
            continue;
        input.images[d] = m_overlays[d].toImage();
        input.spots[d] = RoiReference::detectedSpots(detection);
        for (int i = SpotRoiPlan::first(d); i < SpotRoiPlan::first(d) + SpotRoiPlan::count(d); ++i)
            if (input.current.items()[i].state == RoiState::Pending)
                input.rows.append(i);
    }
    RoiReferenceDialog preview(std::move(input), this);
    const auto result = preview.exec();
    m_referencePath = preview.referencePath();
    if (result != QDialog::Accepted)
        return;
    const auto matches = preview.checked();
    if (matches.isEmpty())
        return;
    auto next = m_plan;
    QString error;
    for (const auto &p : matches) {
        const int d = int(p.row >= SpotRoiPlan::first(1));
        if (next.rois().items()[p.row].state != RoiState::Pending ||
            !next.assign(d, p.row - SpotRoiPlan::first(d), p.spot.index, error)) {
            UiTheme::setStatus(m_message, error.isEmpty() ? tr("匹配状态已改变，请重新预览。") : error,
                               UiTheme::Tone::Warning);
            return;
        }
    }
    m_plan = std::move(next);
    markEdited();
    const auto active = detector();
    if (std::none_of(matches.cbegin(), matches.cend(), [active](const auto &p) { return int(p.row >= 60) == active; }))
        m_detector->setCurrentText(SpotRoiPlan::name(int(matches.first().row >= 60)));
    if (reviewing())
        emit assignmentsChanged();
    else
        showReview();
    UiTheme::setStatus(m_message, tr("已按参考位置配对 %1 个光斑，请核对晶体编号。").arg(matches.size()));
}

void RoiDetectionDialog::loadSchemes() {
    auto folder = WorkspacePaths::directory(Workflow::Roi, Kind::Config);
    if (folder.isEmpty())
        folder = QFileInfo(m_source).absolutePath();
    const auto paths = QFileDialog::getOpenFileNames(this, tr("合并已有 ROI 方案"), folder,
                                                      tr("XRI ROI (*.roi.json *.json)"));
    if (paths.isEmpty())
        return;
    QVector<QByteArray> plans;
    for (const auto &path : paths) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            UiTheme::setStatus(m_message, tr("无法读取方案。%1").arg(file.errorString()), UiTheme::Tone::Error);
            return;
        }
        plans.append(file.readAll());
    }
    QString error;
    if (!m_plan.merge(plans, error)) {
        UiTheme::setStatus(m_message, error, UiTheme::Tone::Error);
        return;
    }
    markEdited();
    if (reviewing())
        emit assignmentsChanged();
    else
        showReview();
    UiTheme::setStatus(m_message, tr("已合并 %1 份 ROI 方案。").arg(paths.size()));
}

void RoiDetectionDialog::savePlan() {
    if (isBusy())
        return;
    QString error;
    const auto bytes = m_plan.analysisPlan(error);
    if (bytes.isEmpty()) {
        UiTheme::setStatus(m_message, error, UiTheme::Tone::Warning);
        return;
    }
    const auto path = SavePaths::saveConfigDialog(
        this, Workflow::Roi, m_source, tr("保存通用 ROI"), "matched-spots.roi.json", tr("XRI ROI (*.roi.json)"),
        QFileInfo(m_source).absoluteDir().filePath(QFileInfo(m_source).completeBaseName() + ".roi.json"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(".roi.json", Qt::CaseInsensitive)) {
        UiTheme::setStatus(m_message, tr("ROI 方案的文件名应以 .roi.json 结尾。"), UiTheme::Tone::Error);
        return;
    }
    try {
        for (int d = 0; d < 2; ++d) {
            const auto dims = HdfFile::inspect(m_source, "/entry/data/" + SpotRoiPlan::name(d)).dims;
            if (dims.size() != 3 || dims[1] != quint64(m_plan.size(d).height()) ||
                dims[2] != quint64(m_plan.size(d).width())) {
                UiTheme::setStatus(m_message, tr("扫描的探测器尺寸已改变，请重新核对。"), UiTheme::Tone::Error);
                return;
            }
        }
        FileCommit::writeBytes(path, bytes);
    } catch (const std::exception &e) {
        UiTheme::setStatus(m_message, tr("无法保存方案。%1").arg(QString::fromUtf8(e.what())), UiTheme::Tone::Error);
        return;
    }
    m_savedPath = QFileInfo(path).absoluteFilePath();
    const auto source = m_source;
    const auto saved = m_savedPath;
    emit edited();
    emit schemeSaved(source, saved);
    returnToDetection();
    updateProgress();
    UiTheme::setStatus(m_message, tr("已保存通用 ROI · %1").arg(QDir::toNativeSeparators(saved)), UiTheme::Tone::Ready);
}

void RoiDetectionDialog::showReview() {
    const int d = detector();
    if (d < 0 || reviewing() || isBusy())
        return;
    const int first = SpotRoiPlan::first(d), count = SpotRoiPlan::count(d);
    const auto &result = m_plan.detection(d);
    const auto &ids = result.ids;
    const auto &centers = result.centers;
    const auto &masks = result.masks;
    const auto size = m_plan.size(d);
    QMultiHash<QPoint, int> hits;
    for (int i = 0; i < masks.size(); ++i)
        for (const auto &pixel : masks[i])
            hits.insert(pixel, i);

    auto review = new QWidget;
    auto layout = new QVBoxLayout(review);
    layout->setContentsMargins(0, 0, 0, 0);

    auto split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    auto table = new QTableWidget(count, 4);
    table->setObjectName("SpotRoiCrystalMatches");
    table->setHorizontalHeaderLabels({tr("晶体"), tr("状态"), tr("光斑编号"), tr("像素数")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setMinimumSectionSize(62);
    for (int row = 0; row < count; ++row) {
        table->setItem(row, 0, new QTableWidgetItem(m_plan.rois().items()[first + row].label));
        for (int col = 1; col < table->columnCount(); ++col)
            table->setItem(row, col, new QTableWidgetItem);
        for (int col = 0; col < table->columnCount(); ++col)
            table->item(row, col)->setTextAlignment(Qt::AlignCenter);
    }
    auto scene = new QGraphicsScene(review);
    scene->setSceneRect(0, 0, size.width(), size.height());
    const bool hasPreview = m_overlays[d].size() == size;
    QImage base(size, QImage::Format_RGB32);
    if (hasPreview)
        base = m_overlays[d].toImage().convertToFormat(QImage::Format_RGB32);
    else
        base.fill(QColor(31, 35, 43));
    auto image = scene->addPixmap({});
    QVector<QGraphicsSimpleTextItem *> labels;
    for (const int id : ids) {
        auto label = new SpotLabel(id);
        label->setData(0, int(labels.size()));
        scene->addItem(label);
        labels.append(label);
    }
    QPen outlinePen(QColor(250, 203, 80), 2);
    outlinePen.setCosmetic(true);
    auto outline = scene->addRect({}, outlinePen);
    auto view = new SpotMaskView(scene);
    view->setObjectName("SpotRoiMaskView");
    view->zoomChanged = [view, labels, centers] { placeCrystalLabels(view, labels, centers); };
    view->setToolTip(tr("选择晶体后，点击对应光斑。"));
    auto previewGroup = new QGroupBox(SpotRoiPlan::name(d));
    auto previewLayout = new QVBoxLayout(previewGroup);
    WorkflowUi::compact(previewLayout);
    previewLayout->addWidget(view);
    split->addWidget(previewGroup);
    auto panel = new QWidget;
    auto panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->addWidget(table, 1);
    auto candidates = new QComboBox;
    candidates->setObjectName("OverlappingSpotCandidates");
    candidates->setPlaceholderText(tr("选择此处的光斑"));
    candidates->hide();
    panelLayout->addWidget(candidates);
    split->addWidget(panel);
    split->setSizes({690, 430});
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 0);

    auto controls = new QHBoxLayout;
    auto invalid = new QPushButton(tr("标记失效"));
    auto clear = new QPushButton(tr("清除所选 ROI"));
    auto reset = WorkflowUi::button("rotate-ccw", tr("复位视图"));
    auto draw = WorkflowUi::button("scan", tr("补画矩形"));
    draw->setObjectName("DrawMissingSpotRoi");
    draw->setCheckable(true);
    draw->setEnabled(hasPreview);
    draw->setToolTip(hasPreview ? tr("先选一个晶体，再拖动框选漏检的光斑。")
                                : tr("请先识别当前探测器，获取底图后再补框。"));
    auto advance = new QCheckBox(tr("设置后跳到下一个未设置晶体"));
    advance->setChecked(true);
    invalid->setObjectName("InvalidateSpotRois");
    clear->setObjectName("ClearSpotRois");
    auto pending = new QPushButton(tr("选中未设置"));
    pending->setObjectName("SelectPendingSpotRois");
    pending->setToolTip(tr("只选中当前探测器尚未确认的晶体，不改变其状态。"));
    auto rowButtons = new QHBoxLayout;
    rowButtons->addWidget(pending);
    rowButtons->addWidget(invalid);
    rowButtons->addWidget(clear);
    panelLayout->addLayout(rowButtons);
    controls->addWidget(reset);
    controls->addWidget(draw);
    controls->addWidget(advance);
    controls->addStretch(1);
    auto other = WorkflowUi::button("chevron-right", tr("切换到 %1").arg(SpotRoiPlan::name(1 - d)));
    other->setObjectName("OtherSpotRoiDetector");
    other->setVisible(m_detector->count() == 2);
    controls->addWidget(other);
    connect(other, &QPushButton::clicked, review, [this, d] { m_detector->setCurrentText(SpotRoiPlan::name(1 - d)); });
    layout->addLayout(controls);
    layout->addWidget(split, 1);
    auto actions = new QHBoxLayout;
    auto status = m_message;
    auto detect = WorkflowUi::button("play", tr("识别当前探测器"));
    detect->setObjectName("DetectUnmatchedDetector");
    detect->setVisible(!hasPreview);
    connect(detect, &QPushButton::clicked, review, [this] { run(false); });
    auto back = WorkflowUi::button("chevron-left", tr("返回识别结果"));
    back->setObjectName("ReturnToSpotRoiResults");
    actions->addWidget(detect);
    const auto instruction = result.report.isEmpty() ? tr("尚未识别该探测器，可直接识别或载入已有记录。")
                           : masks.isEmpty() ? tr("未检测到光斑。请补画矩形、合并已有 ROI 或核对后标记失效。")
                           : tr("选中一个晶体，再点击光斑或编号。绿色为已匹配，黄色为保留的原 ROI。");
    auto tip = new QLabel(instruction);
    tip->setWordWrap(true);
    connect(draw, &QPushButton::toggled, review, [this, view, tip, instruction, candidates](bool on) {
        candidates->hide();
        view->setBoxMode(on);
        tip->setText(on ? tr("在探测器图上拖动框选。松开后自动返回光斑匹配。") : instruction);
    });
    actions->addWidget(tip, 1);
    actions->addWidget(back);
    layout->addLayout(actions);

    auto selectedRows = [table] { return table->selectionModel()->selectedRows(); };
    auto selectRow = [table](int row) {
        table->setCurrentCell(row, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        table->scrollToItem(table->item(row, 0));
    };
    auto showSelection = [this, selectedRows, outline, first] {
        const auto selected = selectedRows();
        outline->hide();
        if (selected.size() == 1) {
            const auto &roi = m_plan.rois().items()[first + selected.first().row()];
            if (roi.state == RoiState::Valid) {
                outline->setRect(QRectF(roi.rect));
                outline->show();
            }
        }
    };
    auto refresh = [this, d, first, count, base, hasPreview, masks, view, ids, labels, image, table,
                    pending, showSelection] {
        const auto matches = m_plan.matches(d);
        const auto &output = m_plan.rois();
        auto picture = base;
        for (int i = 0; i < masks.size(); ++i) {
            const int row = matches.indexOf(i);
            if (!hasPreview || row >= 0) {
                const QColor color = row >= 0 ? QColor(42, 209, 138) : QColor(106, 151, 247);
                for (const auto &pixel : masks[i])
                    picture.setPixelColor(pixel, color);
            }
            labels[i]->setBrush(row >= 0 ? QColor(255, 238, 132) : Qt::white);
            labels[i]->setText(row >= 0 ? output.items()[first + row].label : QString::number(ids[i]));
        }
        // Earlier confirmed masks remain visible even after a new run
        // changes a contour or no longer detects that spot.
        QPainter painter(&picture);
        painter.setPen(QPen(QColor(248, 193, 69), 1));
        bool anyPending = false;
        for (int row = 0; row < count; ++row) {
            const auto &roi = output.items()[first + row];
            anyPending |= roi.state == RoiState::Pending;
            if (roi.state == RoiState::Valid && matches[row] < 0) {
                if (roi.mask.isEmpty())
                    painter.drawRect(roi.rect.adjusted(0, 0, -1, -1));
                else
                    painter.drawPoints(roi.mask.constData(), int(roi.mask.size()));
            }
            table->item(row, 1)->setText(roi.state == RoiState::Pending   ? tr("未设置")
                                         : roi.state == RoiState::Invalid ? tr("已失效")
                                         : roi.mask.isEmpty()             ? tr("矩形 ROI")
                                         : matches[row] < 0               ? tr("保留掩膜")
                                                                          : tr("掩膜"));
            table->item(row, 2)->setText(matches[row] < 0 ? QString() : QString::number(ids[matches[row]]));
            const auto area = roi.mask.isEmpty() ? roi.rect.width() * roi.rect.height() : roi.mask.size();
            table->item(row, 3)->setText(roi.state == RoiState::Valid ? QString::number(area) : QString());
        }
        painter.end();
        pending->setEnabled(anyPending);
        image->setPixmap(QPixmap::fromImage(picture));
        view->zoomChanged();
        showSelection();
    };
    connect(this, &RoiDetectionDialog::assignmentsChanged, review, refresh);
    auto advanceFrom = [this, advance, first, count, selectRow](int row) {
        if (!advance->isChecked())
            return;
        for (int step = 1; step < count; ++step) {
            const int next = (row + step) % count;
            if (m_plan.rois().items()[first + next].state == RoiState::Pending) {
                selectRow(next);
                break;
            }
        }
    };
    connect(table, &QTableWidget::itemSelectionChanged, review, [showSelection, candidates] {
        candidates->hide();
        showSelection();
    });
    connect(reset, &QPushButton::clicked, review, [view] { view->resetZoom(); });
    connect(back, &QPushButton::clicked, this, &RoiDetectionDialog::returnToDetection);
    connect(pending, &QPushButton::clicked, review, [this, table, first, count] {
        QItemSelection selection;
        for (int row = 0; row < count; ++row)
            if (m_plan.rois().items()[first + row].state == RoiState::Pending)
                selection.select(table->model()->index(row, 0), table->model()->index(row, table->columnCount() - 1));
        table->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    });
    auto changeRows = [this, selectedRows, first, candidates, refresh, advanceFrom](bool exclude) {
        candidates->hide();
        const auto rows = selectedRows();
        if (rows.isEmpty())
            return;
        for (const auto &row : rows) {
            if (exclude)
                m_plan.invalidate(first + row.row());
            else
                m_plan.clear(first + row.row());
        }
        markEdited();
        refresh();
        UiTheme::setStatus(m_message, exclude ? tr("已标记 %1 个晶体失效。").arg(rows.size())
                                               : tr("已清除 %1 个晶体的设置。").arg(rows.size()));
        if (exclude && rows.size() == 1)
            advanceFrom(rows.first().row());
    };
    connect(invalid, &QPushButton::clicked, review, [changeRows] { changeRows(true); });
    connect(clear, &QPushButton::clicked, review, [changeRows] { changeRows(false); });
    view->boxDrawn = [this, d, first, selectedRows, draw, status, refresh, advanceFrom](const QRect &box) {
        const auto rows = selectedRows();
        if (rows.size() != 1) {
            UiTheme::setStatus(status, tr("匹配时请选择一个晶体。"), UiTheme::Tone::Warning);
            return;
        }
        const int row = rows.first().row();
        if (!m_plan.assignRectangle(d, row, box))
            return;
        draw->setChecked(false);
        markEdited();
        refresh();
        UiTheme::setStatus(status, tr("%1 已补画矩形 ROI · %2 × %3 px")
                                       .arg(m_plan.rois().items()[first + row].label).arg(box.width()).arg(box.height()));
        advanceFrom(row);
    };
    auto matchSpot = [this, d, selectedRows, first, status, ids, refresh, advanceFrom](int spot) {
        const auto selected = selectedRows();
        if (selected.size() != 1)
            return;
        const int row = selected.first().row();
        QString error;
        if (!m_plan.assign(d, row, spot, error)) {
            UiTheme::setStatus(status, error, UiTheme::Tone::Warning);
            return;
        }
        UiTheme::setStatus(status, tr("%1 已匹配光斑 %2。").arg(m_plan.rois().items()[first + row].label).arg(ids[spot]));
        markEdited();
        refresh();
        advanceFrom(row);
    };
    connect(candidates, &QComboBox::activated, review, [candidates, matchSpot](int index) {
        candidates->hide();
        matchSpot(candidates->itemData(index).toInt());
    });
    view->pick = [this, selectedRows, status, hits, ids, candidates, matchSpot](const QPoint &pixel, QGraphicsItem *item) {
        candidates->hide();
        const auto selected = selectedRows();
        if (selected.size() != 1) {
            status->setText(tr("匹配时请选择一个晶体。"));
            return;
        }
        const auto clicked = hits.values(pixel);
        if (clicked.isEmpty() && item && item->data(0).isValid()) {
            matchSpot(item->data(0).toInt());
            return;
        }
        if (clicked.isEmpty()) {
            status->setText(tr("此处没有光斑掩膜。请点击着色区域。"));
            return;
        }
        if (clicked.size() == 1) {
            matchSpot(clicked.first());
            return;
        }
        candidates->clear();
        for (const int i : clicked)
            candidates->addItem(tr("光斑 %1").arg(ids[i]), i);
        candidates->setCurrentIndex(-1);
        candidates->show();
    };
    int initial = 0;
    for (int i = 0; i < count; ++i) {
        if (m_plan.rois().items()[first + i].state == RoiState::Pending) {
            initial = i;
            break;
        }
    }
    selectRow(initial);
    refresh();
    m_pages->addWidget(review);
    m_pages->setCurrentWidget(review);
    emit contextChanged();
}
