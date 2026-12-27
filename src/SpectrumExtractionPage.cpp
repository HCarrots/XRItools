#include "SpectrumProcessingPage.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace {
QLineEdit *field(const char *id, const QString &hint) {
    auto *edit = new QLineEdit;
    edit->setObjectName(id);
    edit->setPlaceholderText(hint);
    edit->setMinimumWidth(80);
    return edit;
}
QDoubleSpinBox *number(const char *id, double value, double minimum = 0., double maximum = 100.) {
    auto *spin = new QDoubleSpinBox;
    spin->setObjectName(id);
    spin->setDecimals(3);
    spin->setRange(minimum, maximum);
    spin->setSingleStep(value < 1. ? .01 : .1);
    spin->setValue(value);
    spin->setKeyboardTracking(false);
    return spin;
}
QLabel *note(const QString &text = {}) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}
QStringList labelsFromText(const QString &text) {
    return text.split(QRegularExpression("[,，;；\\s]+"), Qt::SkipEmptyParts);
}
QJsonArray intervals(const SpectrumWindows &windows) {
    QJsonArray array;
    for (const auto &w : windows)
        array.append(QJsonArray{w.first, w.second});
    return array;
}
[[noreturn]] void invalidInput(const QString &reason) {
    throw std::runtime_error(reason.toUtf8().constData());
}
} // namespace

bool SpectrumProcessingPage::referenceMode() const {
    return m_measureCompton->isChecked() && m_useReference->isChecked();
}

SpectrumProcessingPage::Extraction SpectrumProcessingPage::method() const {
    return Extraction(m_method->currentIndex());
}

void SpectrumProcessingPage::createReferenceControls(QVBoxLayout *controls, QVBoxLayout *review) {
    m_useReference = new QCheckBox(tr("提取高 q 价电子参考"));
    m_useReference->setObjectName("UseValenceReference");
    controls->insertWidget(1, m_useReference);
    m_referenceControls = new QGroupBox(tr("参考晶体与能窗"));
    auto *box = new QVBoxLayout(m_referenceControls);
    WorkflowUi::compact(box);
    auto *fields = new QFormLayout;
    fields->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_referenceQ = number("ValenceHighQ", 9.5);
    m_referenceQ->setSuffix(" Å⁻¹");
    m_referenceCrystals = field("ValenceReferenceCrystals", tr("空白时按 q 初选"));
    auto *pick = new QPushButton(tr("选择…"));
    pick->setObjectName("PickValenceReferences");
    auto *row = new QHBoxLayout;
    row->addWidget(m_referenceCrystals, 1);
    row->addWidget(pick);
    fields->addRow(tr("初选 q 下限"), m_referenceQ);
    fields->addRow(tr("参考晶体"), row);
    fields->addRow(note(tr("手选名单优先。只合并同一样品、动量方向可比的参考谱。组分与 HF 表在第 1 步设置。")));
    m_normalization = field("ValenceNormalization", tr("一个连续区间"));
    m_coreTail = field("ValenceCoreTail", tr("无目标结构的尾部"));
    m_cleanWindows = field("ValenceCleanWindows", tr("峰两侧，避开吸收边"));
    fields->addRow(tr("HF 归一化 / eV"), m_normalization);
    fields->addRow(tr("芯谱尾部 / eV"), m_coreTail);
    fields->addRow(tr("参考洁净区 / eV"), m_cleanWindows);
    box->addLayout(fields);
    box->addWidget(note(tr("能窗写作 起点:终点，多段用逗号分隔。请核对宽谱与近边谱的曝光、通量标度和几何。")));
    auto *other = new QWidget;
    auto *advanced = new QFormLayout(other);
    advanced->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_coreScale = number("ValenceCoreScale", 1., .001);
    m_valenceCutoff = number("ValenceCutoff", 20., .001, 1e5);
    m_sigma = number("ValenceSigma", .08);
    m_rise = number("ValenceRise", .35, .001);
    m_decay = number("ValenceDecay", 1.2, .001);
    advanced->addRow(tr("HF 总芯谱比例"), m_coreScale);
    advanced->addRow(tr("壳层分界 / eV"), m_valenceCutoff);
    advanced->addRow(tr("高斯 σ / a.u."), m_sigma);
    advanced->addRow(tr("奇函数上升 / a.u."), m_rise);
    advanced->addRow(tr("奇函数衰减 / a.u."), m_decay);
    advanced->addRow(note(tr("只拟合奇函数振幅。HF 总芯谱比例与芯电子不对称修正系数不同。")));
    box->addWidget(WorkflowUi::disclosure(tr("HF 与动量轮廓参数"), other));
    auto *fileRow = new QHBoxLayout;
    m_transmission = field("TransmissionTable", tr("可选透过率表 · TSV"));
    auto *browse = WorkflowUi::button("folder-open", tr("选择…"));
    fileRow->addWidget(m_transmission, 1);
    fileRow->addWidget(browse);
    box->addLayout(fileRow);
    const auto tableHint = tr("首列 loss_eV，后接 all 或逐晶体列。宽谱和目标谱都除以透过率，留空不做吸收校正。");
    m_transmission->setToolTip(tableHint);
    box->addWidget(note(tableHint));
    m_buildReference = WorkflowUi::button("chart-line", tr("提取价电子参考"), UiTheme::Tone::Ready);
    m_buildReference->setObjectName("BuildValenceReference");
    box->addWidget(m_buildReference);
    controls->insertWidget(2, m_referenceControls);
    m_referenceInfo = note();
    m_referenceInfo->setObjectName("ValenceReferenceInfo");
    m_profilePlot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_profilePlot->setObjectName("ValenceProfilePlot");
    review->addWidget(m_referenceInfo);
    review->addWidget(m_profilePlot, 1);
    m_cancelReference = WorkflowUi::button("square", tr("取消分析"), UiTheme::Tone::Stop);
    m_cancelReference->hide();
    review->addWidget(m_cancelReference, 0, Qt::AlignRight);
    connect(m_cancelReference, &QPushButton::clicked, this, [this] { m_cancel.store(true); });
    connect(pick, &QPushButton::clicked, this, &SpectrumProcessingPage::editReferenceCrystals);
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("选择逐点透过率表"), m_transmission->text(),
                                                       tr("制表符分隔文本 (*.txt *.tsv)"));
        if (!path.isEmpty())
            m_transmission->setText(path);
    });
    connect(m_buildReference, &QPushButton::clicked, this, &SpectrumProcessingPage::buildReference);
    connect(m_useReference, &QCheckBox::toggled, this, [this](bool enabled) {
        if (!m_restoring) {
            m_method->setCurrentIndex(enabled ? Transfer : Local);
            m_configuredBatchTargets.reset();
        }
        resetSplice();
        emit comptonParametersEdited();
        emit analysisParametersEdited();
    });
    const auto changed = [this] {
        if (referenceMode()) {
            resetSplice();
            emit comptonParametersEdited();
            emit analysisParametersEdited();
        }
    };
    for (auto *edit : {m_referenceCrystals, m_normalization, m_coreTail, m_cleanWindows, m_transmission})
        connect(edit, &QLineEdit::textChanged, this, changed);
    for (auto *spin : {m_referenceQ, m_sigma, m_rise, m_decay, m_coreScale, m_valenceCutoff})
        connect(spin, &QDoubleSpinBox::valueChanged, this, changed);
    showReference();
}

void SpectrumProcessingPage::editReferenceCrystals() {
    const auto &wide = peakInput();
    if (wide.crystals.isEmpty()) {
        message(tr("请先载入宽谱。"), true);
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(tr("按几何选择参考晶体"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *list = new QListWidget;
    list->setMinimumSize(375, 300);
    const auto specified = labelsFromText(m_referenceCrystals->text());
    for (const auto &label : wide.crystals.keys()) {
        const auto g = wide.geometry.value(label);
        const auto &axis = wide.energyForCrystal(label);
        if (axis.isEmpty())
            continue;
        auto *item = new QListWidgetItem(tr("%1   q %2 Å⁻¹   %3°   %4–%5 eV")
            .arg(label).arg(g.qMean, 0, 'f', 3).arg(g.angleDeg, 0, 'f', 2)
            .arg(axis.first(), 0, 'f', 1).arg(axis.last(), 0, 'f', 1), list);
        item->setData(Qt::UserRole, label);
        const bool selected = specified.isEmpty() ? g.qMean >= m_referenceQ->value() : specified.contains(label);
        item->setCheckState(selected ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(list);
    layout->addWidget(note(tr("角度为散射角。样品取向需另行核对。清空文本框可恢复按 q 初选。")));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QStringList picked;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked)
            picked.append(list->item(i)->data(Qt::UserRole).toString());
    if (picked.isEmpty())
        message(tr("未选择参考晶体，原名单已保留。"), true);
    else
        m_referenceCrystals->setText(picked.join(", "));
}

void SpectrumProcessingPage::buildReference() {
    if (m_busy || !referenceMode())
        return;
    try {
        ValenceSettings s;
        s.hf.composition = m_composition->text().trimmed();
        s.hf.hfTable = effectiveHfTable(m_hfTable->text());
        s.hf.highQMin = m_referenceQ->value();
        s.hf.coreScale = m_coreScale->value();
        s.hf.valenceCutoffEv = m_valenceCutoff->value();
        s.sigmaAu = m_sigma->value();
        s.riseAu = m_rise->value();
        s.decayAu = m_decay->value();
        s.references = labelsFromText(m_referenceCrystals->text());
        const bool automatic = s.references.isEmpty();
        if (automatic)
            for (const auto &label : peakInput().crystals.keys()) {
                const double q = peakInput().geometry.value(label).qMean;
                if (std::isfinite(q) && q >= s.hf.highQMin)
                    s.references.append(label);
            }
        if (s.references.isEmpty())
            invalidInput(tr("没有达到初选 q 下限的晶体。请核对宽谱和参考名单。"));
        if (s.hf.composition.isEmpty())
            invalidInput(tr("请在第 1 步填写元素与化学比。"));
        s.hf.normalization = parseWindows(m_normalization->text(), tr("HF 归一化区间"));
        s.hf.coreTail = parseWindows(m_coreTail->text(), tr("芯谱尾部区间"));
        s.hf.cleanReference = parseWindows(m_cleanWindows->text(), tr("参考洁净区"));
        m_referenceSettings = s;
        const auto divisor = separateAcquisition() && m_normalizeNear->isChecked()
            ? std::max<qsizetype>(1, m_current.sources.size()) : 1;
        const auto transmission = m_transmission->text().trimmed();
        start(tr("正在提取高 q 价电子参考…"),
              [this, s, automatic, wide = peakInput(), target = m_current, divisor, transmission,
               separate = separateAcquisition(), revision = m_stitchRevision] {
            Work work;
            work.stitchRevision = revision;
            auto &w = work.referenceWide.emplace(SpectrumProcessing::applyTransmission(wide, transmission));
            auto &t = work.referenceTarget.emplace(separate ? SpectrumProcessing::applyTransmission(target, transmission) : w);
            if (t.intensityUnit != w.intensityUnit)
                invalidInput(tr("目标谱与宽谱强度单位不同，请核对 I₀ 归一化。"));
            if (w.processing.value("transmission").toObject().value("applied").toBool() !=
                t.processing.value("transmission").toObject().value("applied").toBool())
                invalidInput(tr("宽谱与目标谱的透过率校正状态不同，请载入同一处理阶段的数据。"));
            if (divisor > 1) {
                for (auto &row : t.crystals)
                    for (auto &value : row)
                        value /= divisor;
                t.processing["near_edge_scan_divisor"] = double(divisor);
            }
            auto &ref = work.reference.emplace(buildValenceReference(w, s, m_cancel));
            ref.parameters["selection"] = automatic ? "q_threshold" : "explicit";
            ref.parameters["q_threshold_inv_angstrom"] = s.hf.highQMin;
            ref.parameters["near_edge_scan_divisor"] = double(divisor);
            ref.parameters["acquisition"] = separate ? "separate" : "full_scan";
            ref.parameters["wide_processing"] = w.processing;
            work.message = tr("已从 %1 条宽谱构建参考。请检查动量覆盖后进入第 7 步。").arg(ref.labels.size());
            return work;
        });
    } catch (const std::exception &error) {
        message(QString::fromUtf8(error.what()), true);
    }
}

void SpectrumProcessingPage::showReference() {
    m_profilePlot->setVisible(m_reference.has_value());
    m_referenceInfo->setVisible(m_reference.has_value());
    if (!m_reference) {
        m_profilePlot->setCurves({}, {});
        m_referenceInfo->clear();
        return;
    }
    const auto &r = *m_reference;
    const auto &p = r.parameters;
    m_referenceInfo->setText(tr("%1 条参考 · pz %2 至 %3 a.u. · %4 对网格点 · Pearson 补全 %5 点")
        .arg(r.labels.size()).arg(p["pz_min_au"].toDouble(), 0, 'f', 3).arg(p["pz_max_au"].toDouble(), 0, 'f', 3)
        .arg(p["paired_points"].toInt()).arg(p["pearson_filled_points"].toInt()));
    m_referenceInfo->setToolTip(r.labels.join(", "));
    using Draw = SpectrumCurve::Draw;
    using Role = SpectrumCurve::Role;
    m_profilePlot->setCurves({{tr("实测扣芯"), r.pz, r.measured, {}, false, Draw::Line, Role::Original},
                              {tr("平滑偶分量"), r.pz, r.symmetric, {}, true, Draw::Line, Role::Smoothed},
                              {tr("拟合奇分量"), r.pz, r.odd, {}, true, Draw::Line, Role::Fit},
                              {tr("转移参考"), r.pz, r.corrected, {}, false, Draw::Line, Role::Corrected}},
                             tr("价电子康普顿轮廓"), "pz (a.u.)", "J (relative)");
}

void SpectrumProcessingPage::createExtractionControls(QVBoxLayout *controls, QFormLayout *source) {
    m_method = new QComboBox;
    m_method->setObjectName("ExtractionMethod");
    m_method->addItems({tr("窄谱 / 分项拟合"), tr("低 q · 边前 Pearson VII"),
                        tr("跨 q · 价电子参考转移"), tr("按 q 分流 · Pearson / 转移")});
    source->insertRow(1, tr("提取方法"), m_method);
    m_workflowControls = new QGroupBox(tr("逐晶体芯激发提取"));
    m_workflowForm = new QFormLayout(m_workflowControls);
    m_workflowForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_methodHint = note();
    m_workflowForm->addRow(m_methodHint);
    m_splitQ = number("ValenceSplitQ", 0.);
    m_splitQ->setSuffix(" Å⁻¹");
    m_splitQ->setSpecialValueText(tr("请指定分界"));
    m_preEdge = field("PearsonPreEdge", tr("仅填写边前区"));
    m_residualWindows = field("ValenceResidualWindows", tr("留空不扣残余直线"));
    m_workflowForm->addRow(tr("分流 q"), m_splitQ);
    m_workflowForm->addRow(tr("Pearson / eV"), m_preEdge);
    m_workflowForm->addRow(tr("残余直线 / eV"), m_residualWindows);
    m_previewExtraction = WorkflowUi::button("chart-line", tr("预览当前晶体"));
    m_previewExtraction->setObjectName("PreviewExtraction");
    m_workflowForm->addRow(m_previewExtraction);
    controls->addWidget(m_workflowControls);
    auto *test = new QWidget;
    auto *compare = new QFormLayout(test);
    compare->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_compareWindows = field("PolynomialComparisonWindows", tr("可选第二组窗口"));
    m_compare = new QPushButton(tr("比较一次与二次外推"));
    m_compare->setObjectName("ComparePolynomialBaselines");
    compare->addRow(tr("对照窗 / eV"), m_compareWindows);
    compare->addRow(m_compare);
    compare->addRow(note(tr("比较只更新预览，不改变批量参数。")));
    m_sensitivityControls = WorkflowUi::disclosure(tr("窄谱背景敏感性"), test);
    connect(m_compare, &QPushButton::clicked, this, &SpectrumProcessingPage::compareLocalBackgrounds);
    connect(m_compareWindows, &QLineEdit::textChanged, this, &SpectrumProcessingPage::refreshAnalysis);
    connect(m_previewExtraction, &QPushButton::clicked, this, [this] { runExtraction(true); });
    connect(m_method, &QComboBox::currentIndexChanged, this, [this] {
        if (method() != Local) {
            QSignalBlocker block(m_scope);
            if (m_scope->currentIndex() != PerCrystal)
                m_configuredBatchTargets.reset();
            m_scope->setCurrentIndex(PerCrystal);
        }
        refreshAnalysisInput();
        emit analysisParametersEdited();
    });
    const auto invalidate = [this] {
        resetAnalysis();
        emit analysisParametersEdited();
    };
    connect(m_preEdge, &QLineEdit::textChanged, this, invalidate);
    connect(m_residualWindows, &QLineEdit::textChanged, this, invalidate);
    connect(m_splitQ, &QDoubleSpinBox::valueChanged, this, invalidate);
}

void SpectrumProcessingPage::refreshExtractionControls() {
    const auto mode = method();
    const bool local = mode == Local;
    const bool reference = referenceMode();
    m_referenceControls->setVisible(reference);
    m_referenceQ->setEnabled(m_referenceCrystals->text().trimmed().isEmpty());
    m_buildReference->setEnabled(!m_busy && reference && !m_reference &&
                                 !peakInput().crystals.isEmpty() && !m_current.crystals.isEmpty());
    m_scope->setEnabled(local);
    for (auto *group : m_termGroups)
        group->setVisible(local);
    m_sensitivityControls->setVisible(local && m_enabledTerms[0]->isChecked());
    m_compare->setEnabled(!m_busy && !m_targets.isEmpty());
    m_shellWarning->setText(tr("将从最终谱扣除 %1。要保留完整目标边，请勿选择目标壳层。")
                            .arg(m_hfShells->text().isEmpty() ? tr("所选壳层") : m_hfShells->text()));
    m_workflowControls->setVisible(!local);
    m_workflowForm->setRowVisible(m_splitQ, mode == SplitByQ);
    m_workflowForm->setRowVisible(m_preEdge, mode == PearsonTail || mode == SplitByQ);
    m_workflowForm->setRowVisible(m_residualWindows, mode >= Transfer);
    if (mode >= Transfer && !m_reference)
        m_methodHint->setText(tr("请在第 1 步开启「测量 Compton」，再到第 6 步提取高 q 价电子参考。"));
    else if (mode == SplitByQ)
        m_methodHint->setText(tr("平均 q 低于分界时拟合边前尾部，其余转移参考。请按样品与重叠程度设定分界。"));
    else if (mode == PearsonTail)
        m_methodHint->setText(tr("只用边前数据约束零常数项 Pearson VII。短能窗请比较局部背景。"));
    else if (mode == Transfer)
        m_methodHint->setText(tr("按目标几何转移价电子背景，保留目标芯谱。参考覆盖外记为缺失。"));
    m_previewExtraction->setEnabled(canExtract());
}

bool SpectrumProcessingPage::canExtract() const {
    return !m_busy && !m_targets.isEmpty() && method() != Local &&
           (method() == PearsonTail || m_reference.has_value());
}

QString SpectrumProcessingPage::termName(BackgroundComponent term) const {
    if (method() == Local)
        return componentName(term);
    if (term == BackgroundComponent::Polynomial)
        return tr("残余直线");
    if (method() == SplitByQ)
        return tr("价电子背景");
    return method() == PearsonTail ? tr("边前 Pearson VII") : tr("转移价电子背景");
}

void SpectrumProcessingPage::runExtraction(bool previewOnly) {
    if (!canExtract())
        return;
    try {
        const auto mode = method();
        const auto threshold = m_splitQ->value();
        if (mode == SplitByQ && !(threshold > 0))
            invalidInput(tr("请按当前样品的边与背景重叠情况指定分流 q。"));
        const auto selected = previewOnly ? QStringList{m_fitCrystal->currentData().toString()} : batchTargets();
        ValenceSettings settings = m_referenceSettings;
        settings.protectedWindows = parseWindows(m_protected->text(), tr("保护能区"));
        if (mode >= Transfer)
            settings.hf.highResidual = parseWindows(m_residualWindows->text(), tr("残余直线能区"));
        StagedBackgroundSettings tail;
        tail.protectedWindows = settings.protectedWindows;
        const bool needsPearson = mode == PearsonTail || (mode == SplitByQ &&
            std::any_of(selected.cbegin(), selected.cend(), [&](const QString &label) {
                return m_analysisInput.geometry.value(label).qMean < threshold;
            }));
        if (needsPearson) {
            auto &windows = tail.windows[int(BackgroundComponent::ComptonPeak)];
            windows = parseWindows(m_preEdge->text(), tr("Pearson 边前能区"));
            if (windows.isEmpty())
                invalidInput(tr("请填写 Pearson 边前能区。"));
        }
        if (previewOnly && !m_analysis.spectra.isEmpty()) {
            // A completed batch is already a preview for the crystals it contains.
            if (m_analysis.spectra.contains(selected.first())) {
                refreshAnalysis();
                return;
            }
        }
        const auto reference = mode == PearsonTail ? std::optional<ValenceReference>{} : m_reference;
        start(previewOnly ? tr("正在预览芯激发提取…") : tr("正在逐晶体提取芯激发…"),
              [this, selected, mode, threshold, settings, tail, previewOnly, reference,
               wide = m_referenceWide, target = m_analysisInput, revision = m_analysisRevision] {
            Work work;
            work.analysisRevision = revision;
            StagedBackgroundResult batch;
            const QString route = mode == PearsonTail ? "pearson_pre_edge" :
                                  mode == Transfer ? "valence_transfer" : "q_split";
            batch.parameters = {{"background_scope", int(PerCrystal)}, {"extraction_method", route},
                                {"protected_energy_windows_ev", intervals(settings.protectedWindows)}};
            if (mode == SplitByQ)
                batch.parameters["split_q_mean_inv_angstrom"] = threshold;
            if (mode != Transfer)
                batch.parameters["pearson_pre_edge_ev"] = intervals(tail.windows[int(BackgroundComponent::ComptonPeak)]);
            if (reference) {
                batch.parameters["valence_reference"] = reference->parameters;
                batch.parameters["residual_linear_ev"] = intervals(settings.hf.highResidual);
            }
            QJsonObject failures;
            int incomplete = 0;
            for (const auto &label : selected) {
                if (m_cancel.load())
                    return work;
                try {
                    const auto geometry = target.geometry.value(label);
                    if (mode == SplitByQ && !(geometry.qMean > 0 && std::isfinite(geometry.qMean)))
                        invalidInput(tr("缺少分流所需的晶体平均 q。"));
                    StagedSpectrumFit fit;
                    if (mode == PearsonTail || (mode == SplitByQ && geometry.qMean < threshold)) {
                        fit = fitBackgroundStages(tail, target.energyEv, target.crystals.value(label), geometry, m_cancel);
                        const auto &peak = fit.terms.constFind(BackgroundComponent::ComptonPeak).value();
                        fit.total.settings = peak.settings;
                        fit.total.rSquared = peak.rSquared;
                        fit.total.centerEv = peak.centerEv;
                        fit.total.fwhmEv = peak.fwhmEv;
                        fit.total.exponent = peak.exponent;
                        fit.total.method = "pearson_pre_edge";
                    } else {
                        fit = subtractValenceReference(wide, target, label, settings, *reference, m_cancel);
                        const auto &meta = fit.total.parameters;
                        if (meta.value("covered_points").toInt() < meta.value("finite_points").toInt())
                            ++incomplete;
                    }
                    if (previewOnly) {
                        work.target = label;
                        work.preview = std::move(fit);
                        work.message = tr("已预览 %1。").arg(label);
                        return work;
                    }
                    batch.spectra.insert(label, std::move(fit));
                } catch (const std::exception &error) {
                    if (previewOnly)
                        throw;
                    batch.failures[label] = QString::fromUtf8(error.what());
                    failures[label] = batch.failures.value(label);
                }
            }
            batch.parameters["extraction_failures"] = failures;
            batch.parameters["partial_coverage_crystals"] = incomplete;
            work.message = tr("成功 %1 条 · 其中部分覆盖 %2 条 · 失败 %3 条")
                               .arg(batch.spectra.size()).arg(incomplete).arg(batch.failures.size());
            if (!batch.failures.isEmpty())
                work.message += tr(" · %1：%2").arg(batch.failures.firstKey(), batch.failures.first());
            work.error = !batch.failures.isEmpty();
            work.analysis = std::move(batch);
            return work;
        });
    } catch (const std::exception &error) {
        message(QString::fromUtf8(error.what()), true);
    }
}

void SpectrumProcessingPage::compareLocalBackgrounds() {
    if (m_busy || method() != Local || m_targets.isEmpty())
        return;
    try {
        auto cfg = settings(int(BackgroundComponent::Polynomial));
        const auto second = parseWindows(m_compareWindows->text(), tr("对照窗"));
        const auto label = m_fitCrystal->currentData().toString();
        const auto &energy = m_analysisInput.energyEv;
        const auto &input = m_targets.constFind(label).value();
        QVector<SpectrumCurve> curves{{tr("输入谱"), energy, input, {}, false, SpectrumCurve::Draw::Samples,
                                       SpectrumCurve::Role::Input}};
        QStringList info;
        const std::atomic_bool stop{false};
        for (int pass = 0; pass < (second.isEmpty() ? 1 : 2); ++pass) {
            if (pass)
                cfg.windows[0] = second;
            for (int order : {1, 2}) {
                cfg.polynomialOrder = order;
                const auto fit = fitBackgroundComponent(BackgroundComponent::Polynomial, cfg, energy, input, {}, stop);
                const auto name = (pass ? tr("对照窗 · %1 阶") : tr("原窗 · %1 阶")).arg(order);
                curves.append({name, energy, fit.background, {}, pass != 0, SpectrumCurve::Draw::Line,
                               SpectrumCurve::Role::Series, order == 1 ? 1 : 3});
                info.append(tr("%1 R² %2").arg(name).arg(fit.rSquared, 0, 'g', 5));
            }
        }
        m_fitPlot->setCurves(curves, targetName(label), "Energy transfer (eV)", m_analysisInput.intensityUnit);
        m_fitInfo->setText(info.join("    "));
        message(tr("仅比较背景外推，批量设置与已保存结果保持不变。"));
    } catch (const std::exception &error) {
        message(QString::fromUtf8(error.what()), true);
    }
}
