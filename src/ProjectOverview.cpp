#include "MainWindow.h"
#include "Save.h"
#include "SpectroscopyDialog.h"
#include "WorkflowUi.h"
#include <QtWidgets>
#include <algorithm>

void MainWindow::createProject() {
    const auto initial = m_book.path.isEmpty() ? StateStore::lastDirectory(StateStore::Directory::Data)
                                               : QFileInfo(m_book.path).absolutePath();
    const auto path = SavePaths::manualFile(this, tr("新建项目"), tr("XRI 项目 (*.xri)"),
        QDir(initial).filePath(tr("新项目.xri")), "xri", SavePaths::Existing::Reject);
    if (path.isEmpty() || !confirmSessionChange())
        return;
    try {
        SampleStore::Book next;
        next.startProject(QFileInfo(path).completeBaseName());
        next.samples.append(SampleStore::Sample::create(tr("样品 1")));
        next.record(tr("新建项目 %1").arg(next.projectName));
        next.saveProject(path);
        if (!restoreWorkspace(std::move(next), true))
            QMessageBox::warning(this, tr("新建项目"), m_sessionError);
    } catch (const std::exception &error) {
        QMessageBox::warning(this, tr("新建项目"), QString::fromUtf8(error.what()));
    }
}

void MainWindow::projectEvent(const QString &message) {
    if (m_restoring || m_book.samples.isEmpty() || message.trimmed().isEmpty())
        return;
    const auto &sample = m_book.samples.at(m_book.active);
    const auto last = m_book.log.isEmpty() ? QJsonObject{} : m_book.log.last().toObject();
    if ((last.value("message") != message || last.value("sample_id") != sample.id) && !message.endsWith(" · "))
        m_book.record(message, sample.id);
}

void MainWindow::restoreProjectPage() {
    const auto &workspace = m_book.workspace;
    const auto splitter = QByteArray::fromBase64(workspace["browser_splitter"].toString().toLatin1());
    if (!splitter.isEmpty())
        m_browser->restoreState(splitter);
    m_showExplorer->setChecked(workspace.value("show_explorer").toBool(true));
    if (workspace.contains("follow_scans"))
        m_followFiles->setChecked(workspace.value("follow_scans").toBool());
    m_filter->setText(workspace.value("filter").toString());
    const auto module = workspace["active_module"].toString();
    if (module == "roi" || module == "automatic_roi") {
        const auto file = workspace.value("active_roi").toString();
        openAnalysisModule(workspace.value("roi_origin").toString());
        if (!QFileInfo(file).isFile()) {
            statusBar()->showMessage(tr("ROI 扫描文件离线：%1").arg(QDir::toNativeSeparators(file)), 8000);
            return;
        }
        if (module == "roi")
            openRoi(file);
        else
            openAutomaticRoi(file);
    } else {
        openAnalysisModule(module);
    }
}

void MainWindow::projectContents(bool logs) {
    if (!sessionBusy()) {
        try {
            captureSample();
        } catch (const std::exception &error) {
            statusBar()->showMessage(QString::fromUtf8(error.what()), 6000);
            return;
        }
    }
    QDialog dialog(this);
    dialog.setObjectName("ProjectOverview");
    dialog.setWindowTitle(tr("项目概览"));
    dialog.resize(780, 550);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(10);
    auto *heading = new QLabel(m_book.projectName);
    heading->setTextFormat(Qt::PlainText);
    auto font = heading->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() + 3.);
    heading->setFont(font);
    layout->addWidget(heading);
    auto *path = new QLabel(m_book.path.isEmpty() ? tr("尚未保存 · Ctrl+S 保存整个项目") :
                                                   QDir::toNativeSeparators(m_book.path));
    path->setTextFormat(Qt::PlainText);
    path->setWordWrap(true);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(path);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs, 1);
    auto *tree = new QTreeWidget;
    tree->setObjectName("ProjectTree");
    tree->setHeaderLabels({tr("模块、样品与测量"), tr("数据与进度")});
    tree->setAlternatingRowColors(true);
    tree->setUniformRowHeights(true);
    tree->setColumnWidth(0, 320);
    tree->setExpandsOnDoubleClick(false);
    tree->setIndentation(20);
    tabs->addTab(tree, tr("项目内容"));
    auto *history = new QPlainTextEdit;
    history->setObjectName("ProjectHistory");
    history->setReadOnly(true);
    history->setPlainText(m_book.logText());
    history->moveCursor(QTextCursor::End);
    tabs->addTab(history, tr("项目日志 · %1 条").arg(m_book.log.size()));
    tabs->setCurrentIndex(logs ? 1 : 0);

    enum { SampleRole = Qt::UserRole, PageRole, MeasurementRole, ModuleSampleRole, TypeMeasurementRole };
    const auto add = [tree](QTreeWidgetItem *parent, const QString &name, const QString &info,
                            const QString &page, int index, const QString &edge = QString{}) {
        auto *item = new QTreeWidgetItem(QStringList{name, info});
        if (parent)
            parent->addChild(item);
        else
            tree->addTopLevelItem(item);
        item->setData(0, SampleRole, index);
        item->setData(0, PageRole, page);
        item->setData(0, MeasurementRole, edge);
        item->setToolTip(0, name);
        item->setToolTip(1, info);
        return item;
    };
    const auto analysisStatus = [this](const QJsonObject &state, const QString &key) {
        if (state.isEmpty())
            return tr("未开始");
        const auto view = state["project_view"].toObject();
        const auto path = state.value("last_saved_results").toObject().value(key).toString();
        const auto step = view.contains("step") ? tr("第 %1 步 · ").arg(view["step"].toInt() + 1) : QString{};
        if (!path.isEmpty() && !QFileInfo::exists(path))
            return step + tr("结果文件离线");
        if (view["show_volume"].toBool() && path.isEmpty())
            return step + tr("已分箱，随项目保存");
        if (!path.isEmpty())
            return step + tr("已记录参数与结果");
        return step + (view["analysis"].toObject().isEmpty() ? tr("已记录参数") : tr("已记录输入校验"));
    };
    auto current = m_roiOrigin.isEmpty() ? currentModule() : m_roiOrigin;
    if (current == "air_background" || (current == "browser" && m_file.isEmpty()) || current == "roi" ||
        current == "automatic_roi")
        current = "spectroscopy";
    const auto section = [&](const QString &name, const QString &page, const QIcon &icon) {
        auto *item = add(nullptr, name, tr("%1 个样品").arg(m_book.samples.size()), page, -1);
        item->setIcon(0, icon);
        item->setExpanded(page == current || page == "spectroscopy");
        item->setData(0, ModuleSampleRole, moduleSample(page));
        return item;
    };
    auto *spectroscopy = section(tr("谱学"), "spectroscopy", WorkflowUi::icon("chart-line"));
    auto *imaging = section(tr("成像"), "imaging", WorkflowUi::icon("image"));
    auto *contrast = section(tr("IXS 衬度分析"), "ixs", WorkflowUi::icon("layers"));
    const auto fileCount = m_book.workspace.value("browser").toObject().value("files").toArray().size();
    auto *browser = add(nullptr, tr("数据浏览"), tr("本项目已导入 %1 个扫描文件").arg(fileCount), "browser", -1);
    browser->setIcon(0, WorkflowUi::icon("folder-open"));
    if (current == "browser")
        tree->setCurrentItem(browser);
    auto *fields = section(tr("去空气散射"), "air_image", QIcon(":/assets/air-scattering.svg"));
    auto *merging = section(tr("多角度 q 合并"), "q_merge", QIcon(":/assets/q-merge.svg"));
    const auto sampleRow = [&](QTreeWidgetItem *parent, int index, const QString &info) {
        const auto page = parent->data(0, PageRole).toString();
        auto *item = add(parent, m_book.samples.at(index).name, info, page, index);
        if (index == parent->data(0, ModuleSampleRole).toInt()) {
            auto active = item->font(0);
            active.setBold(true);
            item->setFont(0, active);
            if (page == current)
                tree->setCurrentItem(item);
        }
        return item;
    };
    for (int i = 0; i < m_book.samples.size(); ++i) {
        const auto &sample = m_book.samples.at(i);
        const auto spec = sample.state["spectroscopy"].toObject();
        const auto measurements = spec["measurements"].toArray();
        auto *spectra = sampleRow(spectroscopy, i, measurements.isEmpty() ? tr("未添加测量")
                                                                        : tr("%1 项测量").arg(measurements.size()));
        spectra->setExpanded(i == spectroscopy->data(0, ModuleSampleRole).toInt() || m_book.samples.size() <= 3);
        QHash<QString, QTreeWidgetItem *> types;
        for (const auto &value : measurements) {
            const auto measurement = value.toObject();
            const auto key = measurement["scan_type"].toString("xrs");
            auto *type = types.value(key);
            if (!type) {
                type = add(spectra, SpectroscopyDialog::measurementTypeName(key), {}, "spectroscopy", i);
                type->setExpanded(true);
                types.insert(key, type);
            }
            const auto saved = measurement["last_saved_results"].toObject();
            QStringList detail{tr("%1 个扫描").arg(measurement["scans"].toArray().size())};
            const auto target = measurement["target_edge"].toObject();
            if (!target.isEmpty())
                detail.prepend(target["element"].toString() + " " + target["shell"].toString());
            if (measurement["has_raw"].toBool() || saved.contains("raw"))
                detail.append(tr("原始谱"));
            if (measurement["has_corrected"].toBool() || saved.contains("near_edge_text") || saved.contains("near_edge_hdf5"))
                detail.append(tr("扣背景谱"));
            const auto id = measurement["id"].toString();
            auto *entry = add(type, measurement["name"].toString(), detail.join(" · "), "spectroscopy", i, id);
            // Double-clicking a type resumes its active measurement, or its first one.
            if (type->childCount() == 1 || id == spec["active_measurement_id"].toString())
                type->setData(0, TypeMeasurementRole, id);
            if (id == spec["active_measurement_id"].toString()) {
                auto active = entry->font(0);
                active.setBold(true);
                entry->setFont(0, active);
            }
        }
        for (auto it = types.cbegin(); it != types.cend(); ++it)
            it.value()->setText(1, tr("%1 项测量").arg(it.value()->childCount()));
        const auto airCount = std::count_if(measurements.cbegin(), measurements.cend(), [](const auto &entry) {
            return entry.toObject()["parameters"].toObject()["air_mode"].toInt() > 0;
        });
        if (!measurements.isEmpty())
            add(spectra, tr("逐晶体谱本底"), tr("%1 项测量已启用扣除").arg(airCount), "air_background", i);
        const auto field = sample.state["air_image"].toObject();
        const auto file = QFileInfo(field["source_path"].toString()).fileName();
        sampleRow(fields, i, file.isEmpty() ? tr("选择探测器图像") : field["detector"].toString() + " · " + file);
        const auto inputs = sample.state["q_merge"].toObject()["sources"].toArray();
        sampleRow(merging, i, tr("%1 个谱仪状态").arg(inputs.size()));
        sampleRow(imaging, i, analysisStatus(sample.state["imaging"].toObject(), "reconstruction"));
        sampleRow(contrast, i, analysisStatus(sample.state["ixs"].toObject(), "volume"));
    }
    int traces = 0;
    for (const auto &group : m_book.comparison.value("groups").toArray())
        traces += int(group.toObject()["series"].toArray().size());
    auto *comparison = add(nullptr, tr("数据比较"), tr("%1 条谱线").arg(traces), "comparison", -1);
    comparison->setIcon(0, WorkflowUi::icon("layers"));
    const auto prediction = m_book.workspace.value("prediction").toObject();
    const auto source = prediction.value("source") == QStringLiteral("file")
        ? QFileInfo(prediction.value("table").toObject().value("source_path").toString()).fileName()
        : prediction.value("composition").toString();
    auto *predict = add(nullptr, tr("谱预测"), source, "prediction", -1);
    predict->setIcon(0, QIcon(":/assets/predict-spectrum.svg"));

    if (current == "comparison" || current == "prediction")
        tree->setCurrentItem(current == "comparison" ? comparison : predict);

    auto *buttons = new QDialogButtonBox;
    auto *open = buttons->addButton(tr("打开所选"), QDialogButtonBox::AcceptRole);
    auto *close = buttons->addButton(tr("关闭"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    open->setVisible(!logs);
    open->setEnabled(!sessionBusy());
    connect(tabs, &QTabWidget::currentChanged, open, [open](int tab) { open->setVisible(!tab); });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(open, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(tree, &QTreeWidget::itemActivated, open, &QPushButton::click);
    if (dialog.exec() != QDialog::Accepted || !tree->currentItem() || sessionBusy())
        return;
    auto *row = tree->currentItem();
    const auto index = row->data(0, SampleRole).toInt();
    const auto page = row->data(0, PageRole).toString();
    auto measurement = row->data(0, MeasurementRole).toString();
    if (measurement.isEmpty())
        measurement = row->data(0, TypeMeasurementRole).toString();
    enterModule(page, index, measurement);
}
