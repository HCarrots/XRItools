#include "WorkflowUi.h"

namespace WorkflowUi {
InlineProgress::InlineProgress(QWidget *owner, const QString &title, int maximum, const QString &cancelText)
    : QWidget(owner->window()) {
    setObjectName("InlineProgress");
    setAttribute(Qt::WA_NoMousePropagation);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::BusyCursor);
    auto *area = new QVBoxLayout(this);
    area->setContentsMargins(0, 0, 0, 0);
    area->addStretch();
    auto *footer = new QFrame;
    footer->setAutoFillBackground(true);
    footer->setFrameShape(QFrame::StyledPanel);
    area->addWidget(footer);
    auto *row = new QHBoxLayout(footer);
    compact(row);
    label = new QLabel(title);
    label->setTextFormat(Qt::PlainText);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar = new QProgressBar;
    bar->setRange(0, maximum);
    bar->setValue(0);
    cancel = new QPushButton(cancelText);
    cancel->setObjectName("CancelInlineProgress");
    cancel->setCursor(Qt::PointingHandCursor);
    UiTheme::setTone(cancel, UiTheme::Tone::Stop);
    row->addWidget(label, 2);
    row->addWidget(bar, 1);
    row->addWidget(cancel);
}

void InlineProgress::run() {
    auto *host = parentWidget();
    QPointer<QWidget> focus(host->focusWidget());
    const bool drops = host->acceptDrops();
    host->setAcceptDrops(false);
    host->installEventFilter(this);
    setGeometry(host->rect());
    show();
    raise();
    setFocus();
    m_wait.exec();
    host->removeEventFilter(this);
    host->setAcceptDrops(drops);
    hide();
    if (focus && focus->isVisible())
        focus->setFocus();
}

bool InlineProgress::eventFilter(QObject *object, QEvent *event) {
    if (object == parentWidget()) {
        if (event->type() == QEvent::Resize)
            setGeometry(parentWidget()->rect());
        if (event->type() == QEvent::Close) {
            event->ignore();
            cancel->click();
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

bool InlineProgress::event(QEvent *event) {
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
            cancel->click();
        event->accept();
        return true;
    }
    return QWidget::event(event);
}

void showGuide(QWidget *parent, GuidePage current) {
    if (auto *open = parent->findChild<QDialog *>("InteractionGuide", Qt::FindDirectChildrenOnly)) {
        if (auto *tabs = open->findChild<QTabWidget *>("GuidePages"))
            tabs->setCurrentIndex(int(current));
        open->raise();
        open->activateWindow();
        return;
    }
    auto *dialog = new QDialog(parent);
    dialog->setObjectName("InteractionGuide");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QCoreApplication::translate("WorkflowUi", "操作与快捷键"));
    auto *layout = new QVBoxLayout(dialog);
    auto *tabs = new QTabWidget;
    tabs->setObjectName("GuidePages");
    layout->addWidget(tabs, 1);
    const auto page = [tabs](const QString &title, const QList<QPair<QString, QString>> &commands) {
        auto *body = new QWidget;
        auto *form = new QFormLayout(body);
        form->setLabelAlignment(Qt::AlignLeft);
        form->setVerticalSpacing(11);
        form->setHorizontalSpacing(20);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        for (const auto &[shortcut, description] : commands) {
            auto *key = new QLabel(shortcut);
            key->setProperty("sectionTitle", true);
            auto *info = new QLabel(description);
            info->setWordWrap(true);
            form->addRow(key, info);
        }
        tabs->addTab(scrollBody(body), title);
    };
    page(QCoreApplication::translate("WorkflowUi", "数据浏览"), {
        {"Ctrl+N   /   Ctrl+O", QCoreApplication::translate("WorkflowUi", "新建项目 / 打开项目。可在同一个项目中添加多个样品。")},
        {"Ctrl+S", QCoreApplication::translate("WorkflowUi", "保存整个项目，包括工作区、全部样品、测量、分析结果、比较与日志。")},
        {"Ctrl+Alt+P", QCoreApplication::translate("WorkflowUi", "项目概览。双击测量或分析模块恢复工作，切到日志页查看处理记录。")},
        {"Ctrl+I   /   Ctrl+Shift+O", QCoreApplication::translate("WorkflowUi", "从磁盘导入或批量导入。导入列表随当前项目保存。切换样品时列表保持不变，每项测量单独选择扫描。")},
        {"Ctrl+Shift+S", QCoreApplication::translate("WorkflowUi", "打开谱学工作区")},
        {QCoreApplication::translate("WorkflowUi", "右键文件树"), QCoreApplication::translate("WorkflowUi", "在谱学列表中定位扫描，或复制文件和节点路径。")},
        {"Ctrl+F   /   Ctrl+L", QCoreApplication::translate("WorkflowUi", "筛选已加载节点 / 输入数据集路径")},
        {"Ctrl+1   /   2   /   3", QCoreApplication::translate("WorkflowUi", "图形 / 表格 / 详情")},
        {QCoreApplication::translate("WorkflowUi", "Ctrl 单击图形"), QCoreApplication::translate("WorkflowUi", "定位表中数值，双击单元格返回图形并标记该点。")},
        {"Alt+↑   /   Alt+↓", QCoreApplication::translate("WorkflowUi", "上一个 / 下一个文件。勾选“同一通道”可保持路径和帧。")},
        {"Alt+←   /   Alt+→", QCoreApplication::translate("WorkflowUi", "上一帧 / 下一帧。勾选“固定色标”可按同一范围比较。")},
        {"Σ", QCoreApplication::translate("WorkflowUi", "点“帧求和”累加所有帧，或指定首帧和末帧。点“单帧”返回原帧。")},
        {"Ctrl+C   /   Ctrl+Shift+C", QCoreApplication::translate("WorkflowUi", "复制表格选区 / 附带表头复制。采样预览只复制显示的点。")},
        {"F6", QCoreApplication::translate("WorkflowUi", "显示或隐藏文件树")},
    });
    page(QCoreApplication::translate("WorkflowUi", "谱学与绘图"), {
        {"Ctrl+W", QCoreApplication::translate("WorkflowUi", "从 ROI 或复核页返回当前步骤。在谱学主页返回数据浏览。")},
        {QCoreApplication::translate("WorkflowUi", "添加扫描"), QCoreApplication::translate("WorkflowUi", "先选样品，再添加测量并选择类型和吸收边。直接添加扫描会自动建立第一项测量。")},
        {QCoreApplication::translate("WorkflowUi", "保存并比较"), QCoreApplication::translate("WorkflowUi", "在第 5 步保存总谱，然后选择要比较的数据列。")},
        {"Alt+1 … Alt+8", QCoreApplication::translate("WorkflowUi", "切换到可用的谱学步骤。")},
        {"Ctrl+Enter", QCoreApplication::translate("WorkflowUi", "进入下一步。编辑数值时单按 Enter 只确认输入。")},
        {QCoreApplication::translate("WorkflowUi", "扫描列表"), QCoreApplication::translate("WorkflowUi", "选中行用于管理扫描，勾选框决定哪些扫描参与计算。")},
        {QCoreApplication::translate("WorkflowUi", "剔除首帧"), QCoreApplication::translate("WorkflowUi", "默认开启，逐个晶体判断是否剔除首帧。第 3 步控制弹性拟合，第 4、5 步控制样品谱。调整样品谱开关后重新计算 Q 并叠加。")},
        {QCoreApplication::translate("WorkflowUi", "晶体表"), QCoreApplication::translate("WorkflowUi", "第 5 步选「总谱」可单看求和曲线。用 Ctrl 或 Shift 多选晶体后点击叠看，纳入或排除晶体才会改变求和。")},
        {QCoreApplication::translate("WorkflowUi", "左键拖动 / 滚轮"), QCoreApplication::translate("WorkflowUi", "框选放大 / 以指针为中心缩放。ROI 编辑区左键用于画框。")},
        {QCoreApplication::translate("WorkflowUi", "Shift 拖动 / 中键拖动"), QCoreApplication::translate("WorkflowUi", "在浏览图和谱线上平移。双击复位。")},
        {QCoreApplication::translate("WorkflowUi", "固定横轴"), QCoreApplication::translate("WorkflowUi", "切换同单位的谱线时保留当前横轴范围。")},
        {QCoreApplication::translate("WorkflowUi", "谱图图例"), QCoreApplication::translate("WorkflowUi", "悬停高亮，单击单独查看一条谱线，再次单击或按 Esc 恢复。")},
        {QCoreApplication::translate("WorkflowUi", "扣后谱"), QCoreApplication::translate("WorkflowUi", "上下图共用横轴，各自缩放纵轴。点「叠加显示」可用同一纵轴比较。")},
        {QCoreApplication::translate("WorkflowUi", "右键谱图"), QCoreApplication::translate("WorkflowUi", "按当前能区适配纵轴、调整采样标记、复制高清谱图或导出 PNG 和 PDF。")},
        {QCoreApplication::translate("WorkflowUi", "能窗输入框内的准星"), QCoreApplication::translate("WorkflowUi", "点击准星，再在能量图上拖动。按住 Ctrl 追加一段，Ctrl+Z 撤销。")},
        {"Esc", QCoreApplication::translate("WorkflowUi", "取消正在进行的框选或平移。")},
    });
    page(QCoreApplication::translate("WorkflowUi", "数据比较"), {
        {QCoreApplication::translate("WorkflowUi", "工具 → 数据比较"),
         QCoreApplication::translate("WorkflowUi", "勾选项目中的原始谱、扣背景谱或目录中的谱文件。计算谱和实验谱可放在同一能区。")},
        {"Ctrl+I", QCoreApplication::translate("WorkflowUi", "从文件添加谱线")},
        {"Ctrl+S", QCoreApplication::translate("WorkflowUi", "将比较随项目保存。导入旧版比较文件时保留原文件。")},
        {QCoreApplication::translate("WorkflowUi", "平滑与对齐"), QCoreApplication::translate("WorkflowUi", "选中谱线后设置 SG 平滑或能量平移。原始点可叠加查看，原始值随数据一起导出。")},
        {"Insert", QCoreApplication::translate("WorkflowUi", "添加谱线，在导入清单中核对通道和能区。")},
        {"1   /   2   /   3   /   4   /   5",
         QCoreApplication::translate("WorkflowUi", "叠加 / 瀑布 / 比值 / 差谱 / 概览")},
        {"F   /   L   /   G", QCoreApplication::translate("WorkflowUi", "自动量程 / 对数纵轴 / 网格")},
        {"Ctrl+Z   /   Ctrl+Y", QCoreApplication::translate("WorkflowUi", "撤销 / 重做数据比较中的编辑")},
        {"Ctrl+W", QCoreApplication::translate("WorkflowUi", "返回数据浏览器，保留当前比较。")},
    });
    page(QCoreApplication::translate("WorkflowUi", "ROI 与分析"), {
        {QCoreApplication::translate("WorkflowUi", "切换页面"),
         QCoreApplication::translate("WorkflowUi", "使用顶部切换栏直接进入另一个模块。再次打开时保留当前步骤。")},
        {"Ctrl+W", QCoreApplication::translate("WorkflowUi", "从分析进入 ROI 或复核页时，返回原步骤。其他页面返回数据浏览。")},
        {"Ctrl+S", QCoreApplication::translate("WorkflowUi", "保存整个项目，包括自动 ROI 候选光斑和匹配草稿。谱分解掩膜需先应用。")},
        {QCoreApplication::translate("WorkflowUi", "手动 ROI"),
         QCoreApplication::translate("WorkflowUi", "谱学使用弹性扫描，成像和 IXS 使用样品文件。单击已有框选择晶体，拖动绘制选区。")},
        {QCoreApplication::translate("WorkflowUi", "参考位置"),
         QCoreApplication::translate("WorkflowUi", "寻找临近光斑默认搜索全部晶体。可在预览中改为仅所选晶体。应用勾选后，用 Shift 单击修正中心。")},
        {"Ctrl / Shift · Delete · Ctrl+Z",
         QCoreApplication::translate("WorkflowUi", "在手动 ROI 表格中多选或连选，按 Delete 清除所选，按 Ctrl+Z 撤销编辑。")},
        {QCoreApplication::translate("WorkflowUi", "自动 ROI"),
         QCoreApplication::translate("WorkflowUi", "识别后可用参考粗配对预览候选掩膜。核对 60 和 15 个晶体，明确标记失效项，全部确认后保存通用 ROI。")},
        {QCoreApplication::translate("WorkflowUi", "成像与 IXS"),
         QCoreApplication::translate("WorkflowUi", "校验输入后查看标定、剖面或三维结果。点击右上方返回按钮退出报告或参数页。")},
    });
    page(QCoreApplication::translate("WorkflowUi", "谱预测"), {
        {"Ctrl+Enter", QCoreApplication::translate("WorkflowUi", "用当前配比与几何计算 DABAX 截面谱。勾选计算计数率可填写实验条件。")},
        {"Ctrl+I", QCoreApplication::translate("WorkflowUi", "导入两列截面表，核对能量轴和截面单位。")},
        {QCoreApplication::translate("WorkflowUi", "选择曲线"),
         QCoreApplication::translate("WorkflowUi", "截面叠图默认输出总截面。点图例可改选芯电子或价电子，也可切换到计数率或指定壳层。")},
        {QCoreApplication::translate("WorkflowUi", "加入数据比较"),
         QCoreApplication::translate("WorkflowUi", "将所选谱线的完整数据加入当前比较，保留已有谱线。没有能区交集时会新建能区。")},
        {"Ctrl+S", QCoreApplication::translate("WorkflowUi", "预测参数、导入的截面表和已加入比较的谱线随项目保存。")},
    });
    page(QCoreApplication::translate("WorkflowUi", "去空气散射"), {
        {"Ctrl+I", QCoreApplication::translate("WorkflowUi", "直接打开扫描文件，选择 MINIPIX 或 LAMBDA。默认求和所有帧，也可指定首末帧。")},
        {QCoreApplication::translate("WorkflowUi", "估计并扣除"),
         QCoreApplication::translate("WorkflowUi", "先保护光斑再拟合二维弥散本底。半径与保护宽度以像素为单位。仅凭图像不能判定本底全来自空气。")},
        {QCoreApplication::translate("WorkflowUi", "逐帧 · 机器学习"),
         QCoreApplication::translate("WorkflowUi", "从光斑外学习条纹。可选择相同几何的移动样品训练扫描。检查拟合区域和疑似截顶提示，未测空白时请谨慎解释净强度。")},
        {QCoreApplication::translate("WorkflowUi", "三图对照"),
         QCoreApplication::translate("WorkflowUi", "滚轮同步缩放，拖动平移，双击复位。关闭增强预览可查看带正负号的未平滑净图。")},
        {QCoreApplication::translate("WorkflowUi", "导出结果"),
         QCoreApplication::translate("WorkflowUi", "HDF5 内的 net_counts 等于原始求和减去估计本底。增强图只作预览。项目保存输入和参数，重开时重新计算。")},
    });
    page(QCoreApplication::translate("WorkflowUi", "多角度 q 合并"), {
        {"Ctrl+I", QCoreApplication::translate("WorkflowUi", "添加同一样品、同一吸收边的逐晶体谱。也可拖入多个第 5 步结果目录。")},
        {QCoreApplication::translate("WorkflowUi", "分箱"),
         QCoreApplication::translate("WorkflowUi", "按平均 q 或逐点 q(E) 分箱。单击柱形查看实测谱，星号表示只覆盖部分能区。")},
        {QCoreApplication::translate("WorkflowUi", "重叠区"),
         QCoreApplication::translate("WorkflowUi", "默认先在各状态内平均，再对状态等权合并。核对各状态的倍率和扫描次数。")},
        {QCoreApplication::translate("WorkflowUi", "缺测区"),
         QCoreApplication::translate("WorkflowUi", "默认留空。短缺口只在两端有实测值时线性估算，估算结果单独保存。")},
        {"Ctrl+S", QCoreApplication::translate("WorkflowUi", "随样品保存文件路径和参数。重开项目时从源谱重算，导出结果可独立读取。")},
    });
    tabs->setCurrentIndex(int(current));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setText(QCoreApplication::translate("WorkflowUi", "关闭"));
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(624, 486);
    dialog->show();
}

QString selectedCells(const QTableView *table, bool headers, int role) {
    // The browser uses a contiguous block. Crystal tables can also have
    // non-adjacent rows. Keep the table's order, omitting hidden rows.
    auto ranges = table->selectionModel()->selection();
    if (ranges.isEmpty())
        return {};
    std::sort(ranges.begin(), ranges.end(), [](const auto &a, const auto &b) { return a.top() < b.top(); });
    const auto *model = table->model();
    const bool rowIndices = !table->verticalHeader()->isHidden();
    QString result;
    const auto appendLine = [&](const QStringList &fields) {
        if (!result.isEmpty())
            result += '\n';
        result += fields.join('\t');
    };
    for (const auto &range : ranges) {
        if (headers && result.isEmpty()) {
            QStringList fields;
            if (rowIndices)
                fields << QString{};
            for (int col = range.left(); col <= range.right(); ++col)
                if (!table->isColumnHidden(col))
                    fields << model->headerData(col, Qt::Horizontal).toString();
            appendLine(fields);
        }
        for (int row = range.top(); row <= range.bottom(); ++row) {
            if (table->isRowHidden(row))
                continue;
            QStringList fields;
            if (headers && rowIndices)
                fields << model->headerData(row, Qt::Vertical).toString();
            for (int col = range.left(); col <= range.right(); ++col) {
                if (table->isColumnHidden(col))
                    continue;
                const auto index = model->index(row, col);
                auto text = index.data(role).toString();
                const auto state = index.data(Qt::CheckStateRole);
                if (text.isEmpty() && state.isValid())
                    text = state.toInt() == Qt::Checked ? "1" : "0";
                fields << text.replace('\t', ' ').replace('\n', ' ').replace('\r', ' ');
            }
            appendLine(fields);
        }
    }
    return result;
}

QAction *enableTableCopy(QTableView *table, int role) {
    table->setContextMenuPolicy(Qt::ActionsContextMenu);
    const auto add = [table, role](const QString &title, const QKeySequence &key, bool headers) {
        auto *copy = new QAction(title, table);
        copy->setShortcut(key);
        copy->setShortcutContext(Qt::WidgetShortcut);
        copy->setEnabled(false);
        table->addAction(copy);
        QObject::connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, copy, [copy, table] {
            copy->setEnabled(table->selectionModel()->hasSelection());
        });
        QObject::connect(table->model(), &QAbstractItemModel::modelReset, copy, [copy] { copy->setEnabled(false); });
        QObject::connect(copy, &QAction::triggered, table, [table, role, headers] {
            const auto text = selectedCells(table, headers, role);
            if (!text.isEmpty())
                QGuiApplication::clipboard()->setText(text);
        });
        return copy;
    };
    auto *copy = add(QCoreApplication::translate("WorkflowUi", "复制选区"), QKeySequence::Copy, false);
    add(QCoreApplication::translate("WorkflowUi", "复制选区及表头"), QKeySequence("Ctrl+Shift+C"), true);
    return copy;
}
} // namespace WorkflowUi
