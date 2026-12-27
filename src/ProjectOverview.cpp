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
    tree->setHeaderLabels({tr("项目内容"), tr("数据与进度")});
    tree->setAlternatingRowColors(true);
    tree->setUniformRowHeights(true);
    tree->setColumnWidth(0, 320);
    tree->setExpandsOnDoubleClick(false);
    tree->setIndentation(20);
    tabs->addTab(tree, tr("工作区 · %1 个样品").arg(m_book.samples.size()));
    auto *history = new QPlainTextEdit;
    history->setObjectName("ProjectHistory");
    history->setReadOnly(true);
    history->setPlainText(m_book.logText());
    history->moveCursor(QTextCursor::End);
    tabs->addTab(history, tr("项目日志 · %1 条").arg(m_book.log.size()));
    tabs->setCurrentIndex(logs ? 1 : 0);

    const auto add = [tree](QTreeWidgetItem *parent, const QString &name, const QString &info,
                            const QString &page, int index, const QString &edge = QString{}) {
        auto *item = new QTreeWidgetItem(QStringList{name, info});
        if (parent)
            parent->addChild(item);
        else
            tree->addTopLevelItem(item);
        item->setData(0, Qt::UserRole, index);
        item->setData(0, Qt::UserRole + 1, page);
        item->setData(0, Qt::UserRole + 2, edge);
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
    for (int i = 0; i < m_book.samples.size(); ++i) {
        const auto &sample = m_book.samples.at(i);
        const auto spec = sample.state["spectroscopy"].toObject();
        const auto measurements = spec["measurements"].toArray();
        const auto scans = sample.state["browser"].toObject()["files"].toArray().size();
        auto *row = add(nullptr, sample.name, tr("%1 个扫描文件 · %2 项测量").arg(scans).arg(measurements.size()),
                        "browser", i);
        row->setIcon(0, WorkflowUi::icon("folder-open"));
        if (i == m_book.active) {
            auto active = row->font(0);
            active.setBold(true);
            row->setFont(0, active);
            tree->setCurrentItem(row);
        }
        auto *spectra = add(row, tr("谱学"), measurements.isEmpty() ? tr("未添加测量") :
                            tr("%1 项测量").arg(measurements.size()), "spectroscopy", i);
        for (const auto &value : measurements) {
            const auto measurement = value.toObject();
            const auto saved = measurement["last_saved_results"].toObject();
            QStringList detail{tr("%1 个扫描").arg(measurement["scans"].toArray().size())};
            const auto target = measurement["target_edge"].toObject();
            if (!target.isEmpty())
                detail.prepend(target["element"].toString() + " " + target["shell"].toString());
            if (measurement["has_raw"].toBool() || saved.contains("raw"))
                detail.append(tr("原始谱"));
            if (measurement["has_corrected"].toBool() || saved.contains("near_edge_text") || saved.contains("near_edge_hdf5"))
                detail.append(tr("扣背景谱"));
            add(spectra, measurement["name"].toString(), detail.join(" · "), "spectroscopy", i,
                measurement["id"].toString());
        }
        const auto airCount = std::count_if(measurements.cbegin(), measurements.cend(), [](const auto &entry) {
            return entry.toObject()["parameters"].toObject()["air_mode"].toInt() > 0;
        });
        if (!measurements.isEmpty())
            add(spectra, tr("逐晶体谱本底"), tr("%1 项测量已启用扣除").arg(airCount), "air_background", i);
        const auto field = sample.state["air_image"].toObject();
        const auto file = QFileInfo(field["source_path"].toString()).fileName();
        auto *air = add(row, tr("低q全场空气散射"),
                        file.isEmpty() ? tr("选择探测器图像") : field["detector"].toString() + " · " + file,
                        "air_image", i);
        air->setIcon(0, QIcon(":/assets/air-scattering.svg"));
        add(row, tr("成像"), analysisStatus(sample.state["imaging"].toObject(), "reconstruction"), "imaging", i);
        add(row, tr("IXS 衬度分析"), analysisStatus(sample.state["ixs"].toObject(), "volume"), "ixs", i);
        row->setExpanded(i == m_book.active || m_book.samples.size() <= 3);
        spectra->setExpanded(true);
    }
    int traces = 0;
    for (const auto &group : m_book.comparison["groups"].toArray())
        traces += int(group.toObject()["series"].toArray().size());
    auto *comparison = add(nullptr, tr("数据比较"), tr("%1 条谱线").arg(traces), "comparison", -1);
    comparison->setIcon(0, WorkflowUi::icon("layers"));
    const auto prediction = m_book.workspace.value("prediction").toObject();
    const auto source = prediction.value("source") == QStringLiteral("file")
        ? QFileInfo(prediction.value("table").toObject().value("source_path").toString()).fileName()
        : prediction.value("composition").toString();
    auto *predict = add(nullptr, tr("谱预测"), source, "prediction", -1);
    predict->setIcon(0, QIcon(":/assets/predict-spectrum.svg"));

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
    const auto index = row->data(0, Qt::UserRole).toInt();
    const auto page = row->data(0, Qt::UserRole + 1).toString();
    if (index >= 0 && !selectSample(index)) {
        QMessageBox::warning(this, tr("切换样品"), m_sessionError);
        return;
    }
    if (page == "spectroscopy")
        openSpectroscopy()->selectMeasurement(row->data(0, Qt::UserRole + 2).toString());
    else if (page == "imaging")
        openImaging();
    else if (page == "ixs")
        openBondImaging();
    else if (page == "comparison")
        openDataComparison();
    else if (page == "prediction")
        openPrediction();
    else if (page == "air_image")
        openAirBackground(false);
    else if (page == "air_background")
        openSpectralAir();
    else
        showWorkspace(m_browser);
}
