#include "AirImageWorkspace.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingIO.h"
#include "MainWindow.h"
#include "ProjectArchive.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "SampleBrowser.h"
#include "Save.h"
#include "SpectroscopyDialog.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include "compare/ProjectWindow.h"
#include "prediction/PredictionPage.h"
#include "qmerge/QMergePage.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QtWidgets>
#include <algorithm>
#include <utility>

namespace {
bool sameName(const QString &left, const QString &right) {
    return left.normalized(QString::NormalizationForm_C)
               .compare(right.normalized(QString::NormalizationForm_C), Qt::CaseInsensitive) == 0;
}

QWidget *ownerFor(QWidget *main) {
    QWidget *active = QApplication::activeWindow();
    return active && main->isAncestorOf(active) ? active : main;
}

QString sampleModule(const QString &page) {
    if (page == "air_background")
        return QStringLiteral("spectroscopy");
    if (page == "spectroscopy" || page == "imaging" || page == "ixs" || page == "air_image" || page == "q_merge")
        return page;
    return {};
}
} // namespace

void MainWindow::buildSampleActions(QMenu *file) {
    m_saveSession = file->addAction(WorkflowUi::icon("save"), tr("保存项目"), QKeySequence::Save);
    m_saveSession->setObjectName("SaveSession");
    connect(m_saveSession, &QAction::triggered, this, [this] { saveCurrent(); });
    addAction(m_saveSession);
    auto *copy = file->addAction(tr("项目另存为…"), this, [this] { saveCurrent(true); });
    copy->setObjectName("SaveProjectAs");
    file->addSeparator();
    auto *overview = file->addAction(WorkflowUi::icon("layers"), tr("项目概览…"), this, [this] { projectContents(); });
    overview->setObjectName("ProjectContents");
    overview->setShortcut(QKeySequence("Ctrl+Alt+P"));
    auto *logs = file->addAction(tr("项目日志…"), this, [this] { projectContents(true); });
    logs->setObjectName("ProjectLog");
    file->addSeparator();
    m_newSample = file->addAction(WorkflowUi::icon("plus"), tr("添加样品…"));
    m_newSample->setObjectName("NewSample");
    connect(m_newSample, &QAction::triggered, this, [this] { promptSampleName(true); });
    auto *rename = file->addAction(tr("重命名当前样品…"), this, [this] { promptSampleName(false); });
    rename->setObjectName("RenameSample");
    auto *add = file->addAction(tr("导入旧版样品…"), this, &MainWindow::importSample);
    add->setObjectName("AddExistingSample");
    file->addSeparator();
}
void MainWindow::buildSampleSelector() {
    auto *bar = new QWidget(menuBar());
    bar->setObjectName("SampleBar");
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(4, 1, 4, 1);
    layout->setSpacing(4);
    m_projectTitle = new QToolButton;
    m_projectTitle->setObjectName("ActiveProject");
    m_projectTitle->setAutoRaise(true);
    m_projectTitle->setIcon(WorkflowUi::icon("layers"));
    m_projectTitle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_projectTitle->setAccessibleName(tr("项目概览"));
    connect(m_projectTitle, &QToolButton::clicked, this, [this] { projectContents(); });
    layout->addWidget(m_projectTitle);
    m_sampleControls = new QWidget;
    m_sampleControls->setObjectName("ModuleSampleControls");
    auto *controls = new QHBoxLayout(m_sampleControls);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(4);
    layout->addWidget(m_sampleControls);
    auto *label = new QLabel(tr("样品"));
    controls->addWidget(label);
    m_samples = new QComboBox;
    m_samples->setObjectName("ActiveSample");
    m_samples->setAccessibleName(tr("当前样品"));
    m_samples->setMinimumContentsLength(10);
    m_samples->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_samples->setFixedWidth(132);
    label->setBuddy(m_samples);
    controls->addWidget(m_samples);
    auto *create = new QToolButton;
    create->setObjectName("CreateSample");
    create->setAutoRaise(true);
    create->setDefaultAction(m_newSample);
    controls->addWidget(create);
    auto *save = new QToolButton;
    save->setDefaultAction(m_saveSession);
    save->setObjectName("SaveActiveSample");
    save->setAutoRaise(true);
    layout->addWidget(save);
    menuBar()->setCornerWidget(bar);
    connect(m_samples, &QComboBox::activated, this, [this](int index) {
        if (!selectSample(index)) {
            refreshSampleContext();
            QMessageBox::warning(this, tr("切换样品"), m_sessionError);
        }
    });
}

void MainWindow::updateSampleControls() {
    // The browser belongs to the project. Spectroscopy has its own selector.
    const auto module = currentModule();
    m_sampleControls->setVisible(module != "spectroscopy" && module != "comparison" && module != "prediction" &&
                                 module != "browser");
    // QMenuBar caches the corner geometry when only its children change.
    // Refresh the same widget so the sample selector fits without a window resize.
    auto *menu = menuBar();
    if (auto *bar = menu->cornerWidget(); bar && bar->size() != bar->sizeHint())
        menu->setCornerWidget(bar);
}

QString MainWindow::currentSessionPath() const {
    return m_book.path;
}
void MainWindow::refreshSampleContext() {
    m_book.assignPaths();
    const auto &active = m_book.samples.at(m_book.active);
    const auto folder = active.outputFolder();
    SavePaths::setProjectDirectories(this, m_book.root, folder);
    for (auto *editor : std::as_const(m_roiEditors))
        editor->updateDraftLocation(active.id);
    const QSignalBlocker block(m_samples);
    m_samples->clear();
    for (const auto &sample : std::as_const(m_book.samples)) {
        m_samples->addItem(sample.name, sample.id);
        m_samples->setItemData(m_samples->count() - 1, QDir::toNativeSeparators(sample.outputFolder()),
                               Qt::ToolTipRole);
    }
    m_samples->setCurrentIndex(m_book.active);
    m_samples->setToolTip(active.name +
                          (folder.isEmpty() ? QString{} : "\n" + QDir::toNativeSeparators(folder)));
    const auto destination = currentSessionPath();
    const bool draft = destination.isEmpty() && !m_book.legacy;
    auto *title = m_welcome->findChild<QLabel *>("BrowserWelcomeTitle");
    title->setText(draft ? tr("XRI 项目") : title->fontMetrics().elidedText(m_book.projectName, Qt::ElideMiddle, 390));
    title->setToolTip(destination);
    m_welcome->findChild<QLabel *>("ProjectWelcomeHint")->setText(
        draft ? tr("新建或打开项目，也可以直接进入谱学，选择样品和测量。") :
                tr("先选择分析模块，再在模块中选择样品。"));
    for (const auto *name : {"WelcomeNewProject", "WelcomeRestoreWorkspace"})
        m_welcome->findChild<QPushButton *>(name)->setVisible(draft);
    m_welcome->findChild<QPushButton *>("WelcomeProjectContents")->setVisible(!draft);
    auto tip = tr("保存项目中的全部样品、工作区、分析结果、数据比较和日志");
    if (!destination.isEmpty())
        tip += "\n" + QDir::toNativeSeparators(destination);
    m_saveSession->setToolTip(tip + "  (Ctrl+S)");
    if (auto *action = findChild<QAction *>("SpecifyWorkspace"))
        action->setToolTip(m_book.root.isEmpty()
                               ? action->text()
                               : tr("当前工作区 %1").arg(QDir::toNativeSeparators(m_book.root)));
    if (m_spectroscopy) {
        m_spectroscopy->setProjectSample(m_book.active, m_samples->toolTip());
        auto *edit = m_spectroscopy->findChild<QLineEdit *>("SpectroscopySampleName");
        if (edit->text() != active.name)
            edit->setText(active.name);
        edit->setToolTip(m_samples->toolTip());
    }
    if (m_imaging)
        m_imaging->refreshOutputDestination();
    if (m_bond)
        m_bond->refreshOutputDestination();
    if (m_comparison)
        m_comparison->setHostContext(tr("项目 · %1").arg(m_book.projectName), m_book.root);
    m_projectTitle->setText(m_projectTitle->fontMetrics().elidedText(m_book.projectName, Qt::ElideMiddle, 142));
    updateSampleControls();
    m_projectTitle->setToolTip(tr("项目概览 · %1 个样品").arg(m_book.samples.size()) +
                               (destination.isEmpty() ? QString{} : "\n" + QDir::toNativeSeparators(destination)));
    updateBrowserTitle();
}
void MainWindow::promptSampleName(bool create) {
    const auto title = create ? tr("添加样品") : tr("重命名当前样品");
    auto name = currentSampleName();
    if (create && !hasNewSpectroscopySample()) {
        int n = int(m_book.samples.size()) + 1;
        do {
            name = tr("样品 %1").arg(n++);
        } while (std::any_of(m_book.samples.cbegin(), m_book.samples.cend(),
                             [&](const auto &entry) { return sameName(name, entry.name); }));
    }
    auto *owner = ownerFor(this);
    bool ok = false;
    name = QInputDialog::getText(owner, title, tr("样品名称"), QLineEdit::Normal, name, &ok).trimmed();
    if (ok && !(create ? addSample(name) : renameSample(name)))
        QMessageBox::warning(owner, title, m_sessionError);
}

bool MainWindow::renameSample(const QString &name) {
    m_sessionError.clear();
    auto &active = m_book.samples[m_book.active];
    const auto clean = name.trimmed();
    if (clean == active.name)
        return true;
    if (clean.isEmpty() ||
        std::any_of(m_book.samples.cbegin(), m_book.samples.cend(), [&](const auto &entry) {
            return entry.id != active.id && sameName(clean, entry.name);
        })) {
        m_sessionError = tr("请填写一个未被使用的样品名称。");
        return false;
    }
    m_book.record(tr("将样品 %1 重命名为 %2").arg(active.name, clean), active.id);
    active.name = clean;
    m_dirty = true;
    refreshSampleContext();
    return true;
}

bool MainWindow::addSample(const QString &name) {
    if (hasNewSpectroscopySample())
        return renameSample(name);
    return appendSample(SampleStore::Sample::create(name));
}

void MainWindow::importSample() {
    const auto path = QFileDialog::getOpenFileName(ownerFor(this), tr("添加已有样品"), m_book.root,
                                                   tr("XRI 样品 (*.sample.json);;JSON (*.json)"));
    if (path.isEmpty())
        return;
    try {
        auto source = readWorkspace(path);
        if (source.isWorkspace())
            ImageUtil::fail(tr("请选择单个样品文件。"));
        // Copy the sample without acquiring write access to the source.
        source.samples.first().path.clear();
        source.samples.first().revision.clear();
        if (hasEmptySample() && m_book.path.isEmpty() && openedFiles().isEmpty() && m_unavailableFiles.isEmpty()) {
            if (restoreWorkspace(std::move(source))) {
                m_dirty = true;
                return;
            }
            if (m_sessionError.isEmpty())
                return;
            ImageUtil::fail(m_sessionError);
        }
        auto sample = source.samples.first();
        if (!source.comparison.isEmpty())
            sample.state["comparison"] = source.comparison;
        if (!source.comparisonDirectory.isEmpty())
            sample.state["comparison_directory"] = source.comparisonDirectory;
        if (source.comparing)
            sample.state["show_comparison"] = true;
        if (source.browsing)
            sample.state["browse_samples"] = true;
        if (appendSample(std::move(sample)))
            return;
    } catch (const std::exception &error) {
        m_sessionError = QString::fromUtf8(error.what());
    }
    QMessageBox::warning(ownerFor(this), tr("添加已有样品"), m_sessionError);
}

bool MainWindow::sessionBusy() const {
    return isExporting() || (m_comparison && m_comparison->isBusy()) || (m_qMerge && m_qMerge->isBusy()) ||
           (m_prediction && m_prediction->isBusy()) || (m_airImage && m_airImage->isBusy()) ||
           (m_spectroscopy && m_spectroscopy->isBusy()) || (m_imaging && m_imaging->isBusy()) ||
           (m_bond && m_bond->isBusy()) || (m_automaticRoi && m_automaticRoi->isBusy()) ||
           std::any_of(m_roiEditors.cbegin(), m_roiEditors.cend(),
                       [](const auto *editor) { return editor->isLoading(); });
}

void MainWindow::captureSample() {
    if (sessionBusy())
        ImageUtil::fail(tr("请等待当前处理完成再切换样品或保存。"));
    syncCurrentRoi();
    if (m_spectroscopy) {
        const auto name = m_spectroscopy->findChild<QLineEdit *>("SpectroscopySampleName")->text();
        if (!renameSample(name))
            ImageUtil::fail(m_sessionError);
    }
    auto &sample = m_book.samples[m_book.active];
    auto state = sample.state;
    const auto browser = browserState();
    // Browsing a file in a fresh viewer does not create a save obligation.
    // Once a session exists, track changes to the actual file list as well.
    if (!currentSessionPath().isEmpty()) {
        const auto files = [](const QJsonObject &view) {
            QStringList result;
            for (const auto &entry : view.value("files").toArray())
                result.append(entry.toObject().value("path").toString());
            return result;
        };
        m_dirty |= files(m_book.workspace.value("browser").toObject()) != files(browser);
    }
    m_book.workspace["browser"] = browser;
    const auto capture = [&](const QString &field, const QJsonValue &value) {
        m_dirty |= state.value(field) != value;
        state[field] = value;
    };
    if (m_spectroscopy)
        capture("spectroscopy", m_spectroscopy->sampleState());
    if (m_imaging)
        capture("imaging", m_imaging->projectState());
    if (m_airImage && (!m_airImage->source().isEmpty() || state.contains("air_image")))
        capture("air_image", m_airImage->state());
    if (m_qMerge && (m_qMerge->hasSources() || state.contains("q_merge")))
        capture("q_merge", m_qMerge->state());
    if (m_bond)
        capture("ixs", m_bond->projectState());
    if (m_automaticRoi) {
        const auto drafts = m_automaticRoi->sampleState();
        if (!drafts.isEmpty())
            capture("automatic_roi", drafts);
        else if (state.contains("automatic_roi")) {
            state.remove("automatic_roi");
            m_dirty = true;
        }
    }
    auto plans = state.value("roi").toArray();
    for (auto it = m_roiEditors.cbegin(); it != m_roiEditors.cend(); ++it) {
        const auto plan = QJsonDocument::fromJson(it.value()->sampleState()).object();
        if (plan.isEmpty())
            continue;
        const QJsonObject entry{{"scan_path", it.key()}, {"plan", plan}};
        auto index = 0;
        while (index < plans.size() && plans.at(index).toObject().value("scan_path") != it.key())
            ++index;
        if (index == plans.size())
            plans.append(entry);
        else
            plans.replace(index, entry);
    }
    if (!plans.isEmpty()) {
        m_dirty |= plans != state.value("roi").toArray();
        state["roi"] = plans;
    }
    sample.state = std::move(state);
    m_book.comparing = m_comparison && m_workspaces->currentWidget() == m_comparison;
    m_book.browsing = m_comparison && m_comparison->browsingSamples();
    if (m_sampleBrowser && m_sampleBrowser->initialized())
        m_book.comparisonDirectory = m_sampleBrowser->chosenDirectory();
    if (m_comparison)
        m_book.comparison = m_comparison->comparisonState();
    auto &workspace = m_book.workspace;
    workspace["active_module"] = currentModule();
    if (m_prediction)
        workspace["prediction"] = m_prediction->state();
    if (m_roiSource.isEmpty()) {
        workspace.remove("active_roi");
        workspace.remove("roi_origin");
    } else {
        workspace["active_roi"] = m_roiSource;
        workspace["roi_origin"] = m_roiOrigin;
    }
    workspace["browser_splitter"] = QString::fromLatin1(m_browser->saveState().toBase64());
    workspace["show_explorer"] = m_showExplorer->isChecked();
    workspace["follow_scans"] = m_followFiles->isChecked();
    workspace["filter"] = m_filter->text();
}

bool MainWindow::hasEmptySample() const {
    if (m_book.samples.size() != 1)
        return false;
    return m_book.samples.first().state.isEmpty() && !m_dirty &&
           !m_bond && !m_imaging && !m_spectroscopy && m_roiEditors.isEmpty() &&
           !m_automaticRoi && (!m_airImage || m_airImage->source().isEmpty()) && (!m_qMerge || !m_qMerge->hasSources()) &&
           !m_book.legacy && (!m_comparison || !m_comparison->hasComparison()) &&
           currentSampleName() == tr("样品 1");
}

bool MainWindow::hasNewSpectroscopySample() const {
    // Only name an untouched placeholder created in this window. A restored
    // sample can have a saved ROI and elastic reference but no measurements.
    return m_spectroscopy && m_spectroscopyStartedEmpty && m_spectroscopy->isVisible() &&
           m_book.samples.size() == 1 && !m_dirty && !sessionBusy() && !m_spectroscopy->currentDetail() &&
           currentSampleName() == tr("样品 1") && !m_imaging && !m_bond &&
           !m_airImage && !m_qMerge && m_roiEditors.isEmpty() && !m_automaticRoi &&
           m_book.samples.first().state.value("spectroscopy") == m_spectroscopy->sampleState();
}

bool MainWindow::appendSample(SampleStore::Sample entry) {
    m_sessionError.clear();
    // Let the first explicitly named sample take the place of the empty start page.
    const bool placeholder = hasEmptySample();
    if (entry.name.isEmpty() ||
        (!placeholder && std::any_of(m_book.samples.cbegin(), m_book.samples.cend(), [&](const auto &other) {
            return entry.id == other.id || sameName(entry.name, other.name);
        }))) {
        m_sessionError = tr("该样品已存在或名称无效。请使用不同的样品名称。");
        return false;
    }
    const auto importedBrowser = entry.state.take("browser").toObject();
    if (placeholder) {
        const bool showing = m_comparison && m_workspaces->currentWidget() == m_comparison;
        const bool predicting = m_prediction && m_workspaces->currentWidget() == m_prediction;
        const bool field = m_airImage && m_workspaces->currentWidget() == m_airImage;
        const bool merging = m_qMerge && m_workspaces->currentWidget() == m_qMerge;
        if (field || merging)
            showWorkspace(m_browser);
        delete m_airImage;
        m_airImage = nullptr;
        delete m_qMerge;
        m_qMerge = nullptr;
        m_book.samples[0] = std::move(entry);
        resumeSample();
        if (showing)
            openDataComparison();
        else if (predicting)
            openPrediction();
        else if (field)
            openAirBackground(false);
        else if (merging)
            openQMerge();
    } else {
        m_book.samples.append(std::move(entry));
        if (!selectSample(int(m_book.samples.size()) - 1)) {
            m_book.samples.removeLast();
            return false;
        }
    }
    if (!importedBrowser.isEmpty())
        restoreBrowser(importedBrowser);
    projectEvent(tr("添加样品 %1").arg(currentSampleName()));
    m_dirty = true;
    return true;
}

void MainWindow::parkSample() {
    if (m_workspaces->currentWidget() != m_browser)
        showWorkspace(m_browser);
    m_parked.insert(
        m_book.samples.at(m_book.active).id,
        SampleWindows{m_spectroscopy, m_imaging, m_bond, m_automaticRoi, m_airImage, m_qMerge, std::move(m_roiEditors)});
    m_spectroscopy = nullptr;
    m_imaging = nullptr;
    m_bond = nullptr;
    m_automaticRoi = nullptr;
    m_airImage = nullptr;
    m_qMerge = nullptr;
    m_roiEditors.clear();
}

void MainWindow::discardSessionWindows() {
    parkSample();
    closeAllFiles();
    m_unavailableFiles.clear();
    for (const auto &windows : std::as_const(m_parked)) {
        delete windows.spectroscopy;
        delete windows.imaging;
        delete windows.bond;
        delete windows.automaticRoi;
        delete windows.airImage;
        delete windows.qMerge;
        qDeleteAll(windows.roiEditors);
    }
    m_parked.clear();
    delete m_comparison;
    m_comparison = nullptr;
    m_sampleBrowser = nullptr;
    delete m_prediction;
    m_prediction = nullptr;
}

void MainWindow::resumeSample() {
    const auto &sample = m_book.samples.at(m_book.active);
    auto windows = m_parked.take(sample.id);
    m_spectroscopy = windows.spectroscopy;
    m_imaging = windows.imaging;
    m_bond = windows.bond;
    m_automaticRoi = windows.automaticRoi;
    m_airImage = windows.airImage;
    m_qMerge = windows.qMerge;
    m_roiEditors = std::move(windows.roiEditors);
    refreshSampleContext();
    syncFiles();
}

int MainWindow::moduleSample(const QString &module) const {
    const auto id = m_book.workspace.value("module_samples").toObject().value(sampleModule(module)).toString();
    for (int i = 0; i < m_book.samples.size(); ++i)
        if (m_book.samples.at(i).id == id)
            return i;
    // An older project has only one active sample. It is also the starting
    // point when a module is opened for the first time.
    return m_book.active;
}

void MainWindow::rememberModuleSample() {
    const auto module = sampleModule(currentModule());
    if (module.isEmpty())
        return;
    auto choices = m_book.workspace.value("module_samples").toObject();
    choices[module] = m_book.samples.at(m_book.active).id;
    m_book.workspace["module_samples"] = choices;
}

void MainWindow::enterModule(const QString &module, int sample, const QString &measurement, bool followBrowser) {
    if (module == "browser") {
        showWorkspace(m_browser);
        return;
    }
    const int target = sample < 0 ? moduleSample(module) : sample;
    const bool sameSample = target == m_book.active;
    if (!switchSample(target)) {
        QMessageBox::warning(this, tr("切换样品"), m_sessionError);
        return;
    }
    if (module == "comparison")
        openDataComparison();
    else if (module == "air_image")
        openAirBackground(followBrowser && sameSample);
    else if (module == "spectroscopy" && !measurement.isEmpty())
        openSpectroscopy()->selectMeasurement(measurement);
    else
        openAnalysisModule(module);
}

bool MainWindow::selectSample(int index) {
    if (index == m_book.active) {
        m_sessionError.clear();
        return true;
    }
    const auto module = m_roiOrigin.isEmpty() ? currentModule() : m_roiOrigin;
    if (!switchSample(index))
        return false;
    if (module == "comparison")
        openDataComparison();
    else
        openAnalysisModule(module);
    return true;
}

bool MainWindow::switchSample(int index) {
    m_sessionError.clear();
    if (index < 0 || index >= m_book.samples.size()) {
        m_sessionError = tr("请选择有效的样品。");
        return false;
    }
    if (index == m_book.active)
        return true;
    try {
        captureSample();
    } catch (const std::exception &error) {
        m_sessionError = QString::fromUtf8(error.what());
        return false;
    }
    parkSample();
    m_book.active = index;
    resumeSample();
    projectEvent(tr("切换到样品 %1").arg(currentSampleName()));
    m_dirty = true;
    return true;
}

void MainWindow::restoreRoiPlan(const QString &file, RoiDialog *editor) {
    const auto &sample = m_book.samples.at(m_book.active);
    for (const auto &value : sample.state.value("roi").toArray()) {
        const auto entry = value.toObject();
        if (QFileInfo(entry.value("scan_path").toString()).canonicalFilePath() == file) {
            editor->restoreSampleState(
                QJsonDocument(entry.value("plan").toObject()).toJson(QJsonDocument::Compact));
            return;
        }
    }
}

SampleStore::Book MainWindow::readWorkspace(const QString &path) {
    auto next = SampleStore::Book::open(path);
    prediction::PredictionPage::validateState(next.workspace.value("prediction").toObject());
    // Verify all measurements before changing the current session. No scans
    // or processing results are opened in the browser until the switch.
    std::unique_ptr<SpectroscopyDialog> check;
    for (const auto &sample : std::as_const(next.samples)) {
        for (const auto *field : {"imaging", "ixs"}) {
            const auto view = sample.state[field].toObject()["project_view"].toObject();
            ProjectArchive::decode(view["analysis"].toObject());
        }
        if (!sample.state.contains("spectroscopy"))
            continue;
        if (!check)
            check = std::make_unique<SpectroscopyDialog>();
        check->restoreSampleState(sample.name, sample.state.value("spectroscopy").toObject());
    }
    return next;
}

bool MainWindow::openSession(const QString &path) {
    m_sessionError.clear();
    try {
        return restoreWorkspace(readWorkspace(path));
    } catch (const std::exception &error) {
        m_sessionError = QString::fromUtf8(error.what());
        return false;
    }
}

void MainWindow::openSessionInteractive(const QString &path) {
    if (!path.isEmpty() && !openSession(path) && !m_sessionError.isEmpty())
        QMessageBox::warning(ownerFor(this), tr("打开项目"), m_sessionError);
}

bool MainWindow::restoreWorkspace(SampleStore::Book next, bool confirmed) {
    m_sessionError.clear();
    compare::CompareProject comparison;
    if (!next.comparison.isEmpty() &&
        !compare::CompareProject::fromState(next.comparison, comparison, m_sessionError))
        return false;
    if (!confirmed && !confirmSessionChange())
        return false;
    const bool migrated = !next.isProject();
    if (migrated) {
        const auto source = next.path.isEmpty() ? next.samples.first().path : next.path;
        if (next.comparisonDirectory.isEmpty())
            next.comparisonDirectory = next.root.isEmpty() ? QFileInfo(source).absolutePath() : next.root;
        QString name = QFileInfo(source).completeBaseName();
        name.remove(QRegularExpression("\\.(sample|workspace)$", QRegularExpression::CaseInsensitiveOption));
        next.startProject(name.isEmpty() ? tr("导入的项目") : name);
        next.legacy = true;
        next.record(tr("导入旧版数据 %1").arg(source));
    }
    QScopedValueRollback<bool> loading(m_restoring, true);
    discardSessionWindows();
    m_book = std::move(next);
    resumeSample();
    restoreBrowser(m_book.workspace.value("browser").toObject());
    if (!m_book.comparison.isEmpty()) {
        // Restoring a cached plot does not need to enumerate the whole workspace.
        ensureComparisonPage();
        m_comparison->restoreComparison(std::move(comparison), m_book.comparison.value("overview").toBool(),
                                        m_book.comparison.value("views").toObject());
        if (m_book.browsing)
            chooseSampleSpectra();
        if (m_book.comparing)
            showWorkspace(m_comparison, tr("数据比较"));
    } else if (m_book.comparing) {
        openDataComparison();
    }
    restoreProjectPage();
    m_dirty = false;
    if (migrated)
        statusBar()->showMessage(tr("已载入旧版数据。保存时将创建 .xri 项目，保留原文件。"), 8000);
    else if (!m_book.path.isEmpty())
        m_book.record(tr("打开项目 %1").arg(m_book.projectName));
    return true;
}

bool MainWindow::saveProjectAs(const QString &path) {
    m_sessionError.clear();
    try {
        if (path.trimmed().isEmpty() || fileRoot(path))
            ImageUtil::fail(tr("请选择未被原始数据使用的 .xri 项目文件名。"));
        captureSample();
        struct Volume {
            BondWorkspace *viewer;
            QString staged, path;
        };
        QList<Volume> saved;
        try {
            m_book.saveProject(path, [this, &saved](SampleStore::Sample &sample, const QString &directory) {
                auto *viewer = sample.id == m_book.samples.at(m_book.active).id ? m_bond : m_parked.value(sample.id).bond;
                if (!viewer)
                    return;
                const auto staged = viewer->saveProjectVolume(directory);
                if (staged.isEmpty())
                    return;
                const auto file = QDir(sample.outputFolder()).filePath(QDir(directory).relativeFilePath(staged));
                saved.append({viewer, staged, file});
                auto ixs = sample.state["ixs"].toObject();
                auto results = ixs["last_saved_results"].toObject();
                results["volume"] = file;
                ixs["last_saved_results"] = results;
                sample.state["ixs"] = ixs;
            });
        } catch (...) {
            for (const auto &item : saved) {
                if (item.staged != item.path || !QFile::remove(item.staged))
                    continue;
                const QFileInfo volume(item.staged);
                const auto inputs = volume.dir().filePath(volume.completeBaseName() + "_inputs");
                if (QFileInfo(inputs).isDir() && !QFileInfo(inputs).isSymLink() && !QFileInfo(inputs).isJunction())
                    FileCommit::removeInvalidDirectory(inputs);
            }
            throw;
        }
        for (const auto &item : saved)
            item.viewer->acceptProjectVolume(item.path);
        if (m_comparison)
            m_comparison->markStored();
        m_spectroscopyStartedEmpty = false;
        m_dirty = false;
        refreshSampleContext();
        if (m_sampleBrowser && m_sampleBrowser->isVisible())
            chooseSampleSpectra();
        return true;
    } catch (const std::exception &error) {
        m_sessionError = QString::fromUtf8(error.what());
        return false;
    }
}

bool MainWindow::saveCurrent(bool copy) {
    auto *owner = ownerFor(this);
    const auto title = copy ? tr("项目另存为") : tr("保存项目");
    if (sessionBusy()) {
        QMessageBox::warning(owner, title, tr("请等待当前处理完成再切换样品或保存。"));
        return false;
    }
    auto path = copy ? QString{} : currentSessionPath();
    if (path.isEmpty()) {
        const auto initial = m_book.path.isEmpty() ? StateStore::lastDirectory(StateStore::Directory::Data)
                                                   : QFileInfo(m_book.path).absolutePath();
        const auto stem = SampleStore::fileStem(m_book.projectName);
        auto suggestion = QDir(initial).filePath(stem + ".xri");
        for (int n = 2; QFileInfo::exists(suggestion) || QFileInfo::exists(SampleStore::Book::suggestedRoot(suggestion)); ++n)
            suggestion = QDir(initial).filePath(stem + '_' + QString::number(n) + ".xri");
        path = SavePaths::manualFile(owner, title, tr("XRI 项目 (*.xri)"), suggestion, "xri", SavePaths::Existing::Reject);
    }
    if (path.isEmpty())
        return false;
    if (!saveProjectAs(path)) {
        QMessageBox::warning(owner, title, m_sessionError);
        return false;
    }
    const auto status = m_book.logWarning.isEmpty()
        ? tr("已保存项目 %1 · %2 个样品").arg(m_book.projectName).arg(m_book.samples.size())
        : m_book.logWarning;
    QScopedValueRollback<bool> suppress(m_restoring, true);
    if (m_spectroscopy && m_spectroscopy->isVisible())
        m_spectroscopy->showSaveStatus(status);
    if (m_imaging && m_imaging->isVisible())
        m_imaging->showSaveStatus(status);
    if (m_bond && m_bond->isVisible())
        m_bond->showSaveStatus(status);
    statusBar()->showMessage(status, 5000);
    return true;
}
bool MainWindow::confirmSessionChange() {
    m_sessionError.clear();
    try {
        captureSample();
    } catch (const std::exception &error) {
        m_sessionError = QString::fromUtf8(error.what());
        statusBar()->showMessage(m_sessionError, 6000);
        return false;
    }
    if (!m_dirty)
        return true;
    const auto answer = QMessageBox::question(
        ownerFor(this), tr("保存修改"),
        tr("是否保存项目「%1」的修改？项目包含全部 %2 个样品及分析状态。").arg(m_book.projectName).arg(m_book.samples.size()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return saveCurrent();
    return answer == QMessageBox::Discard;
}

void MainWindow::configureSpectroscopy() {
    auto *dialog = m_spectroscopy;
    auto &sample = m_book.samples[m_book.active];
    dialog->useSampleSaving(m_samples->model(), m_newSample);
    dialog->setProjectSample(m_book.active, m_samples->toolTip());
    connect(dialog, &SpectroscopyDialog::sampleSelected, this, [this, dialog](int index) {
        if (dialog == m_spectroscopy && !selectSample(index)) {
            dialog->setProjectSample(m_book.active, m_samples->toolTip());
            dialog->showSaveStatus(m_sessionError, true);
        }
    });
    connect(dialog, &SpectroscopyDialog::statusChanged, this, [this, dialog](const QString &text) {
        if (dialog == m_spectroscopy)
            projectEvent(tr("谱学 · %1").arg(text));
    });
    auto *name = dialog->findChild<QLineEdit *>("SpectroscopySampleName");
    name->setPlaceholderText(tr("样品名称"));
    name->setText(sample.name);
    if (sample.state.contains("spectroscopy"))
        dialog->restoreSampleState(sample.name, sample.state.value("spectroscopy").toObject());
    else
        sample.state["spectroscopy"] = dialog->sampleState();
    connect(name, &QLineEdit::editingFinished, this, [this, name, dialog] {
        if (dialog != m_spectroscopy)
            return;
        if (!renameSample(name->text())) {
            name->setText(currentSampleName());
            dialog->showSaveStatus(m_sessionError, true);
        }
    });
    auto *button = dialog->findChild<QToolButton *>("SpectrumSampleMenu");
    auto *menu = new QMenu(button);
    button->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        for (int i = 0; i < m_book.samples.size(); ++i) {
            auto *action = menu->addAction(m_book.samples.at(i).name);
            action->setCheckable(true);
            action->setChecked(i == m_book.active);
            connect(action, &QAction::triggered, this, [this, i] {
                if (!selectSample(i))
                    m_spectroscopy->showSaveStatus(m_sessionError, true);
            });
        }
        menu->addSeparator();
        menu->addAction(m_newSample);
        menu->addAction(findChild<QAction *>("AddExistingSample"));
    });
    connect(dialog, &SpectroscopyDialog::sampleSaveRequested, this, [this] { saveCurrent(); });
    connect(
        dialog, &SpectroscopyDialog::sampleOpenRequested, this,
        [this](const QString &path) {
            if (openSession(path))
                enterModule("spectroscopy");
            else if (!m_sessionError.isEmpty())
                QMessageBox::warning(ownerFor(this), tr("打开项目"), m_sessionError);
        },
        Qt::QueuedConnection);
    connect(dialog, &SpectroscopyDialog::compareSpectrumRequested, this, [this, dialog](const QString &path) {
        if (m_comparison && m_comparison->isBusy()) {
            dialog->showSaveStatus(tr("请等待当前比较完成，再从样品中选择已保存的谱线。"), true);
            return;
        }
        openDataComparison()->openPaths({path}, {{QFileInfo(path).canonicalFilePath(), currentSampleName()}});
    });
}

void MainWindow::configureAnalysis(QWidget *window, const QString &configButton) {
    auto &state = m_book.samples[m_book.active].state;
    if (window == m_imaging) {
        connect(m_imaging, &ImagingDialog::statusChanged, this, [this, window](const QString &text) {
            if (window == m_imaging)
                projectEvent(tr("成像 · %1").arg(text));
        });
        if (state.contains("imaging"))
            m_imaging->restoreProjectState(state.value("imaging").toObject());
        else
            state["imaging"] = m_imaging->projectState();
    } else {
        connect(m_bond, &BondWorkspace::statusChanged, this, [this, window](const QString &text) {
            if (window == m_bond)
                projectEvent(tr("IXS · %1").arg(text));
        });
        if (state.contains("ixs"))
            m_bond->restoreProjectState(state.value("ixs").toObject());
        else
            state["ixs"] = m_bond->projectState();
    }
    auto *config = window->findChild<QPushButton *>(configButton);
    config->setText(tr("导出配置…"));
    config->setAccessibleName(config->text());
    config->setProperty("shortCaption", tr("导出配置"));
    config->setToolTip(tr("将本页参数单独导出为配置文件"));
    auto *save = WorkflowUi::button("save", tr("保存项目"));
    save->setObjectName("SaveAnalysisSample");
    save->setProperty("shortCaption", tr("保存项目"));
    save->setAutoDefault(false);
    save->setAccessibleName(save->text());
    save->setToolTip(tr("保存整个项目  (Ctrl+S)"));
    auto *layout = qobject_cast<QHBoxLayout *>(config->parentWidget()->layout());
    layout->insertWidget(layout->indexOf(config), save);
    connect(save, &QPushButton::clicked, this, [this] { saveCurrent(); });
}

void MainWindow::chooseSampleSpectra() {
    if (m_comparison->isBusy())
        return;
    auto samples = m_book.samples;
    if (m_spectroscopy && !m_spectroscopy->isBusy())
        samples[m_book.active].state["spectroscopy"] = m_spectroscopy->sampleState();
    const auto &current = samples.at(m_book.active);
    auto root = m_book.root;
    if (root.isEmpty() && !m_book.legacy && m_book.comparisonDirectory.isEmpty()) {
        const auto previous = StateStore::value(StateStore::Key::Workspace).toString();
        if (QFileInfo(previous).isDir())
            root = previous;
    }
    if (root.isEmpty() && !current.path.isEmpty())
        root = QFileInfo(current.path).absolutePath();
    if (root.isEmpty() && !m_file.isEmpty() &&
        !QFileInfo(StateStore::lastDirectory(StateStore::Directory::Comparison)).isDir())
        root = QFileInfo(m_file).absolutePath();
    // Omit the untouched placeholder from a fresh, directory-only browser.
    if (samples.size() == 1 && current.revision.isEmpty() && !m_dirty && openedFiles().isEmpty() &&
        !current.state.contains("spectroscopy"))
        samples.clear();
    m_sampleBrowser->setContext(root, samples, m_comparison->hasComparison(), m_book.comparisonDirectory);
    m_comparison->showSampleBrowser(true);
}
