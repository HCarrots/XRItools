#include "PredictionPage.h"
#include "Save.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"

#include <QFutureWatcher>
#include <QJsonArray>
#include <QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace prediction {
namespace {
QLabel *plain(const QString &text = {}) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QToolButton *command(const char *id, const QString &icon, const QString &text) {
    auto *button = WorkflowUi::tool(icon, text);
    button->setText(text);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setObjectName(QString::fromLatin1(id));
    return button;
}

QFormLayout *form(QWidget *panel) {
    auto *layout = new QFormLayout(panel);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->setHorizontalSpacing(7);
    layout->setVerticalSpacing(5);
    return layout;
}

struct Calculation {
    DabaxPrediction spectrum;
    QVector<double> rate;
    QString error;
};

QString number(double value) {
    return QString::number(value, 'g', 10);
}
} // namespace

PredictionPage::PredictionPage(QWidget *parent) : QWidget(parent) {
    setObjectName("SpectrumPredictionWorkspace");
    auto *body = new QVBoxLayout(this);
    body->setContentsMargins(6, 5, 6, 4);
    body->setSpacing(5);
    auto *commands = new QHBoxLayout;
    source_ = new QComboBox;
    source_->setObjectName("CrossSectionSource");
    source_->addItems({tr("截面文件"), QStringLiteral("DABAX")});
    source_->setCurrentIndex(Dabax);
    auto *sourceLabel = plain(tr("截面来源"));
    sourceLabel->setBuddy(source_);
    commands->addWidget(sourceLabel);
    commands->addWidget(source_);
    open_ = command("OpenCrossSection", "folder-open", tr("导入截面…"));
    auto *importShortcut = new QShortcut(QKeySequence("Ctrl+I"), this);
    importShortcut->setContext(Qt::WindowShortcut);
    connect(importShortcut, &QShortcut::activated, open_, &QToolButton::click);
    run_ = command("PredictSpectrum", "play", tr("预测"));
    run_->setToolTip(tr("按当前参数计算谱线 (Ctrl+Enter)"));
    UiTheme::setTone(run_, UiTheme::Tone::Ready);
    export_ = command("ExportSpectrum", "download", tr("导出谱…"));
    add_ = new QPushButton(QIcon(":/assets/compare-spectra.svg"), tr("加入数据比较"));
    add_->setObjectName("AddPredictionToComparison");
    UiTheme::setTone(add_, UiTheme::Tone::Active);
    commands->addWidget(open_);
    commands->addWidget(run_);
    commands->addStretch();
    commands->addWidget(export_);
    commands->addWidget(add_);
    body->addLayout(commands);

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->setChildrenCollapsible(false);
    body->addWidget(splitter, 1);
    scroll_ = new QScrollArea;
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setMinimumWidth(250);
    scroll_->setWidget(parameters());
    splitter->addWidget(scroll_);

    auto *main = new QWidget;
    auto *right = new QVBoxLayout(main);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(4);
    auto *controls = new QHBoxLayout;
    view_ = new QComboBox;
    view_->setObjectName("PredictionPlotMode");
    view_->addItems({tr("截面谱"), tr("计数率"), tr("分壳层")});
    view_->setAccessibleName(tr("显示内容"));
    component_ = new QComboBox;
    component_->setObjectName("PredictionComponent");
    component_->addItems({tr("总截面与分量"), tr("总截面"), tr("芯电子"), tr("价电子")});
    component_->setAccessibleName(tr("截面分量"));
    shell_ = new QComboBox;
    shell_->setObjectName("DabaxShell");
    shell_->setAccessibleName(tr("壳层"));
    controls->addWidget(view_);
    controls->addWidget(component_);
    controls->addWidget(shell_);
    sampleInfo_ = plain();
    sampleInfo_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    sampleInfo_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    controls->addWidget(sampleInfo_, 1);
    auto *reset = WorkflowUi::tool("rotate-ccw", tr("复位谱图"));
    reset->setObjectName("ResetPredictionPlot");
    controls->addWidget(reset);
    right->addLayout(controls);
    plot_ = new SpectrumPlot(main, SpectrumPlot::Style::Spectroscopy);
    plot_->setObjectName("PredictionPlot");
    empty_ = plain();
    empty_->setWordWrap(true);
    empty_->setAlignment(Qt::AlignCenter);
    right->addWidget(plot_, 1);
    right->addWidget(empty_, 1);
    auto *labelRow = new QHBoxLayout;
    auto *nameLabel = plain(tr("谱线名称"));
    name_ = new QLineEdit;
    name_->setObjectName("PredictionSpectrumName");
    name_->setMaxLength(160);
    name_->setClearButtonEnabled(true);
    name_->setToolTip(tr("留空时按当前参数和所选分量命名。"));
    nameLabel->setBuddy(name_);
    labelRow->addWidget(nameLabel);
    labelRow->addWidget(name_, 3);
    cursor_ = plain();
    cursor_->setObjectName("PredictionCursor");
    cursor_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    cursor_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    labelRow->addWidget(cursor_, 2);
    right->addLayout(labelRow);
    splitter->addWidget(main);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({320, 850});

    status_ = plain();
    status_->setObjectName("PredictionStatus");
    status_->setWordWrap(true);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->addWidget(status_);
    connect(plot_, &SpectrumPlot::cursorChanged, cursor_, &QLabel::setText);
    connect(reset, &QToolButton::clicked, plot_, &SpectrumPlot::resetView);
    connect(open_, &QToolButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("导入截面谱"), filePath_);
        if (!path.isEmpty())
            loadCrossSection(path);
    });
    connect(source_, &QComboBox::currentIndexChanged, this, [this] {
        if (restoring_)
            return;
        counts_->setChecked(fromTable());
        updateSource();
        invalidate();
    });
    connect(run_, &QToolButton::clicked, this, [this] { run(); });
    auto *shortcut = new QShortcut(this);
    shortcut->setKeys({QKeySequence("Ctrl+Return"), QKeySequence("Ctrl+Enter")});
    shortcut->setContext(Qt::WindowShortcut);
    connect(shortcut, &QShortcut::activated, run_, &QToolButton::click);
    connect(export_, &QToolButton::clicked, this, &PredictionPage::exportSpectrum);
    connect(add_, &QPushButton::clicked, this, [this] {
        if (hasResult())
            emit addRequested(displayName(), section().energyEv, outputValues(), description(), !fromTable());
    });
    connect(name_, &QLineEdit::textChanged, this, [this] {
        refreshTarget();
        markEdited();
    });
    const auto select = [this] {
        if (!restoring_) {
            refresh();
            markEdited();
        }
    };
    connect(view_, &QComboBox::currentIndexChanged, this, select);
    connect(shell_, &QComboBox::currentIndexChanged, this, select);
    connect(component_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (restoring_)
            return;
        plot_->setIsolatedCurve(index - 1);
        refreshTarget();
        markEdited();
    });
    connect(plot_, &SpectrumPlot::isolatedCurveChanged, this, [this](int index) {
        if (fromTable() || view_->currentIndex() != Sections)
            return;
        const QSignalBlocker block(component_);
        if (component_->currentIndex() != index + 1) {
            component_->setCurrentIndex(index + 1);
            refreshTarget();
            markEdited();
        }
    });
    updateSource();
    refresh();
}

QWidget *PredictionPage::parameters() {
    auto *host = new QWidget;
    auto *stack = new QVBoxLayout(host);
    stack->setContentsMargins(2, 0, 4, 2);
    stack->setSpacing(6);
    material_ = new QGroupBox(tr("材料与散射几何"));
    auto *inputs = form(material_);
    composition_ = new QLineEdit(QStringLiteral("C:1"));
    composition_->setObjectName("DabaxComposition");
    composition_->setPlaceholderText(QStringLiteral("C:2, H:4, O:2"));
    composition_->setToolTip(tr("用元素符号和原子数表示配比，例如 C:2, H:4, O:2。"));
    inputs->addRow(tr("原子配比"), composition_);
    connect(composition_, &QLineEdit::textChanged, this, &PredictionPage::invalidate);
    connect(composition_, &QLineEdit::returnPressed, this, [this] { run(); });
    struct Parameter { const char *key; QString title; double min, max, initial, step; int decimals; };
    const std::array<Parameter, FieldCount> list{{
        {"DabaxAnalyzer", tr("分析器能量 (keV)"), .01, 1000., 9.68, .01, 4},
        {"DabaxAngle", tr("散射角 2θ (°)"), .01, 180., 35., 1., 3},
        {"DabaxFirst", tr("能损下限 (eV)"), 0., 100000., 0., 1., 3},
        {"DabaxLast", tr("能损上限 (eV)"), .001, 100000., 700., 1., 3},
        {"DabaxStep", tr("步长 (eV)"), .001, 10000., .5, .1, 3},
        {"DabaxCutoff", tr("价电子截止 (eV)"), 0., 100000., 20., 1., 3},
        {"DabaxPolarization", tr("垂直偏振 (%)"), 0., 100., 100., 1., 2}
    }};
    for (int i = 0; i < FieldCount; ++i) {
        const auto &spec = list[i];
        auto *field = new QDoubleSpinBox;
        field->setObjectName(QString::fromLatin1(spec.key));
        field->setDecimals(spec.decimals);
        field->setRange(spec.min, spec.max);
        field->setSingleStep(spec.step);
        field->setValue(spec.initial);
        field->setGroupSeparatorShown(false);
        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        field->setMinimumWidth(92);
        inputs->addRow(spec.title, field);
        parameters_[i] = field;
        connect(field, &QDoubleSpinBox::valueChanged, this, &PredictionPage::invalidate);
    }
    parameters_[Cutoff]->setToolTip(tr("结合能低于此值的壳层计入价电子分量。"));
    parameters_[Polarization]->setToolTip(tr("电场垂直于散射面的强度占比。"));
    stack->addWidget(material_);

    filePanel_ = new QGroupBox(tr("双微分截面"));
    auto *table = form(filePanel_);
    fileName_ = plain();
    fileName_->setWordWrap(true);
    fileName_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    fileName_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    table->addRow(fileName_);
    unit_ = new QComboBox;
    unit_->setObjectName("CrossSectionUnit");
    unit_->addItems({QStringLiteral("cm²/(sr·eV)"), QStringLiteral("barn/(sr·eV)")});
    table->addRow(tr("截面单位"), unit_);
    connect(unit_, &QComboBox::currentIndexChanged, this, &PredictionPage::invalidate);
    auto *hint = plain(tr("两列文本，第一列为能量 (eV)，第二列为非负截面。能量须严格递增。"));
    hint->setWordWrap(true);
    hint->setProperty("muted", true);
    table->addRow(hint);
    stack->addWidget(filePanel_);

    counts_ = new QCheckBox(tr("计算计数率"));
    counts_->setObjectName("PredictCountRate");
    stack->addWidget(counts_);
    rates_ = new QGroupBox(tr("实验条件"));
    auto *rateForm = form(rates_);
    constexpr const char *keys[] = {"IncidentFlux", "SolidAngle", "EnergyBandwidth", "NumberDensity",
                                    "Thickness", "SampleFactor", "Reflectivity", "DetectorEfficiency"};
    const QString labels[] = {tr("入射通量 (光子/s)"), tr("立体角 (sr)"), tr("能量带宽 (eV)"),
                              tr("数密度 (cm⁻³)"), tr("厚度 (cm)"), tr("样品几何系数"),
                              tr("分析器反射率"), tr("探测效率")};
    for (int i = 0; i < FactorCount; ++i) {
        auto *field = new QLineEdit;
        field->setObjectName(QString::fromLatin1(keys[i]));
        auto *validator = new QDoubleValidator(field);
        auto locale = QLocale::c();
        locale.setNumberOptions(QLocale::RejectGroupSeparator);
        validator->setLocale(locale);
        validator->setBottom(0.);
        field->setValidator(validator);
        if (i >= SampleFactor)
            field->setText("1");
        else
            field->setPlaceholderText(tr("必填"));
        field->setAccessibleName(labels[i]);
        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        field->setMinimumWidth(84);
        rateForm->addRow(labels[i], field);
        factors_[i] = field;
        connect(field, &QLineEdit::textChanged, this, &PredictionPage::invalidate);
        connect(field, &QLineEdit::returnPressed, this, [this] { run(); });
    }
    stack->addWidget(rates_);
    auto *note = plain(tr("DABAX 用原子轮廓估算谱形和边跃，近边精细结构需要材料特定的响应。"));
    note->setObjectName("DabaxHint");
    note->setWordWrap(true);
    note->setProperty("muted", true);
    stack->addWidget(note);
    stack->addStretch();
    connect(counts_, &QCheckBox::toggled, this, [this](bool checked) {
        rates_->setVisible(checked);
        invalidate();
        if (checked && !restoring_)
            QTimer::singleShot(0, this, [this] { scroll_->ensureWidgetVisible(factors_[Flux]); });
    });
    return host;
}

bool PredictionPage::fromTable() const {
    return source_->currentIndex() == File;
}

const CrossSection &PredictionPage::section() const {
    return fromTable() ? imported_ : dabax_.total;
}

bool PredictionPage::hasResult() const {
    return !busy_ && !section().energyEv.isEmpty() && (!counts_->isChecked() || !rate_.isEmpty());
}

void PredictionPage::updateSource() {
    material_->setVisible(!fromTable());
    scroll_->findChild<QLabel *>("DabaxHint")->setVisible(!fromTable());
    filePanel_->setVisible(fromTable());
    rates_->setVisible(counts_->isChecked());
    fileName_->setText(filePath_.isEmpty() ? tr("未导入") : QFileInfo(filePath_).fileName());
    fileName_->setToolTip(QDir::toNativeSeparators(filePath_));
    scroll_->verticalScrollBar()->setValue(0);
}

void PredictionPage::loadCrossSection(const QString &path) {
    if (busy_) {
        showError(tr("计算中，请稍后导入。"));
        return;
    }
    try {
        auto result = readCrossSection(path);
        {
            QScopedValueRollback<bool> loading(restoring_, true);
            imported_ = std::move(result);
            filePath_ = QFileInfo(path).absoluteFilePath();
            if (!fromTable())
                counts_->setChecked(true);
            source_->setCurrentIndex(File);
            name_->clear();
        }
        updateSource();
        invalidate();
    } catch (const QString &error) {
        showError(error);
    }
}

void PredictionPage::markEdited() {
    if (!restoring_)
        emit edited();
}

void PredictionPage::invalidate() {
    if (restoring_ || busy_)
        return;
    dabax_ = {};
    rate_.clear();
    {
        const QSignalBlocker a(view_), b(shell_), c(component_);
        view_->setCurrentIndex(Sections);
        component_->setCurrentIndex(0);
        shell_->clear();
    }
    refresh();
    markEdited();
}

void PredictionPage::run(bool restoring, int view, int shell, int component) {
    if (busy_ || (fromTable() && imported_.energyEv.isEmpty()))
        return;
    const bool calculateRate = counts_->isChecked();
    Factors factors{};
    if (calculateRate) {
        for (int i = 0; i < FactorCount; ++i) {
            bool ok = false;
            factors[i] = factors_[i]->text().toDouble(&ok);
            if (!ok || !factors_[i]->hasAcceptableInput() || !std::isfinite(factors[i]) ||
                (i == Bandwidth && factors[i] <= 0.)) {
                scroll_->ensureWidgetVisible(factors_[i]);
                factors_[i]->setFocus();
                showError(tr("请填写有效的参数 %1。").arg(factors_[i]->accessibleName()));
                return;
            }
        }
    }
    const auto input = DabaxInput{composition_->text().trimmed(), parameters_[Analyzer]->value(),
        parameters_[Angle]->value(), parameters_[First]->value(), parameters_[Last]->value(),
        parameters_[Step]->value(), parameters_[Cutoff]->value(), parameters_[Polarization]->value() / 100.};
    const auto unit = fromTable() ? CrossSectionUnit(unit_->currentIndex()) : CrossSectionUnit::Barn;
    const auto table = fromTable() ? imported_ : CrossSection{};
    busy_ = true;
    refresh();
    auto *worker = new QFutureWatcher<Calculation>(this);
    connect(worker, &QFutureWatcher<Calculation>::finished, this, [this, worker, restoring, view, shell, component] {
        auto result = worker->result();
        worker->deleteLater();
        busy_ = false;
        dabax_ = std::move(result.spectrum);
        rate_ = std::move(result.rate);
        {
            const QSignalBlocker a(view_), b(shell_), c(component_);
            shell_->clear();
            for (const auto &entry : dabax_.shells) {
                const auto label = entry.info.edge.isEmpty() ? entry.id
                    : entry.id.section(':', 0, 0) + ' ' + entry.info.edge;
                shell_->addItem(QStringLiteral("%1 · %2 eV").arg(label, number(entry.info.bindingEv)));
            }
            if (shell >= 0 && shell < shell_->count())
                shell_->setCurrentIndex(shell);
            const int mode = view < 0 ? (rate_.isEmpty() ? Sections : CountRate) : view;
            view_->setCurrentIndex(mode == Shells && shell_->count() ? Shells
                                   : mode == CountRate && !rate_.isEmpty() ? CountRate : Sections);
            component_->setCurrentIndex(qBound(0, component, component_->count() - 1));
        }
        refresh();
        if (!result.error.isEmpty()) {
            showError(result.error);
        } else if (!restoring) {
            markEdited();
            emit calculated(description());
        }
    });
    // Capture only values: switching workspaces never makes the worker access live controls.
    worker->setFuture(QtConcurrent::run([input, table, unit, factors, calculateRate] {
        Calculation result;
        try {
            if (table.energyEv.isEmpty())
                result.spectrum = predictDabax(input);
            if (calculateRate)
                result.rate = predict(table.energyEv.isEmpty() ? result.spectrum.total : table, factors, unit);
        } catch (const QString &error) {
            result.error = error;
        } catch (const std::exception &error) {
            result.error = QString::fromUtf8(error.what());
        }
        return result;
    }));
}

void PredictionPage::refresh() {
    const auto &cross = section();
    const bool available = !cross.energyEv.isEmpty();
    const int mode = view_->currentIndex();
    const bool components = !fromTable() && available && mode == Sections;
    scroll_->setEnabled(!busy_);
    source_->setEnabled(!busy_);
    open_->setEnabled(!busy_);
    run_->setEnabled(!busy_ && (!fromTable() || available));
    view_->setEnabled(!busy_ && (hasResult() || available));
    auto *modes = static_cast<QStandardItemModel *>(view_->model());
    modes->item(CountRate)->setEnabled(!rate_.isEmpty());
    modes->item(Shells)->setEnabled(shell_->count() > 0);
    component_->setVisible(components);
    shell_->setVisible(mode == Shells);
    component_->setEnabled(!busy_);
    shell_->setEnabled(!busy_);
    name_->setEnabled(!busy_);
    plot_->setVisible(available && !busy_);
    empty_->setVisible(!available || busy_);
    cursor_->clear();
    if (busy_ || !available) {
        empty_->setText(busy_ ? tr("正在计算预测谱…") : fromTable()
            ? tr("拖入两列截面文件，或点击「导入截面」。") : tr("按 Ctrl+Enter 或点击「预测」更新谱图。"));
        plot_->setCurves({}, {});
        sampleInfo_->clear();
        UiTheme::setStatus(status_, busy_ ? tr("计算中…") : tr("等待输入或重新计算"));
        refreshTarget();
        return;
    }
    const auto &x = cross.energyEv;
    const auto span = tr("%1 点 · %2–%3 eV").arg(x.size()).arg(number(x.first()), number(x.last()));
    sampleInfo_->setText(span);
    sampleInfo_->setToolTip(span);
    using Role = SpectrumCurve::Role;
    QVector<SpectrumCurve> curves;
    const auto add = [&](const QString &title, const QVector<double> &values, Role role, int series) {
        curves.append({title, x, values, {}, false, SpectrumCurve::Draw::Line, role, series});
    };
    QString y;
    if (mode == CountRate) {
        add(tr("计数率"), rate_, Role::Input, 0);
        y = tr("计数率 (counts/s)");
    } else if (mode == Shells) {
        add(shell_->currentText(), outputValues(), Role::Input, 0);
        y = QStringLiteral("S(q, ω) (eV⁻¹)");
    } else {
        add(fromTable() ? tr("截面谱") : tr("总截面"), cross.values, Role::Total, 0);
        if (components) {
            add(tr("芯电子"), dabax_.core, Role::Series, 1);
            add(tr("价电子"), dabax_.valence, Role::Series, 2);
        }
        y = tr("截面 (%1)").arg(fromTable() ? unit_->currentText() : QStringLiteral("barn/(sr·eV)"));
    }
    plot_->setCurves(curves, spectrumName(), fromTable() ? tr("能量 (eV)") : tr("能量损失 (eV)"), y);
    if (components)
        plot_->setIsolatedCurve(component_->currentIndex() - 1);
    refreshTarget();
}

QString PredictionPage::spectrumName() const {
    return fromTable() ? QFileInfo(filePath_).completeBaseName()
        : QStringLiteral("%1 · %2 keV · %3°").arg(composition_->text().simplified(),
              number(parameters_[Analyzer]->value()), number(parameters_[Angle]->value()));
}

QString PredictionPage::outputTitle() const {
    if (view_->currentIndex() == Shells)
        return shell_->currentText() + QStringLiteral(" · S(q, ω)");
    if (view_->currentIndex() == CountRate)
        return tr("计数率");
    if (fromTable())
        return tr("截面谱");
    return component_->itemText(qMax(1, component_->currentIndex()));
}

QString PredictionPage::displayName() const {
    return name_->text().trimmed().isEmpty() ? name_->placeholderText() : name_->text().trimmed();
}

QString PredictionPage::description() const {
    const auto mode = view_->currentIndex();
    const auto units = mode == CountRate ? QStringLiteral("counts/s") : mode == Shells ? QStringLiteral("eV⁻¹")
        : fromTable() ? unit_->currentText() : QStringLiteral("barn/(sr·eV)");
    auto text = (fromTable() ? QFileInfo(filePath_).fileName() : QStringLiteral("DABAX · ") + spectrumName()) +
                QStringLiteral(" · %1 (%2)").arg(outputTitle(), units);
    if (!fromTable())
        text += QStringLiteral(" · ΔE %1 eV · Ec %2 eV · P⊥ %3%").arg(number(parameters_[Step]->value()),
            number(parameters_[Cutoff]->value()), number(parameters_[Polarization]->value()));
    if (mode == CountRate) {
        static const QStringList symbols{"I₀", "ΔΩ", "Δω₂", "ρ", "d", "a", "R", "D"};
        QStringList values;
        for (int i = 0; i < FactorCount; ++i)
            values << symbols[i] + "=" + factors_[i]->text();
        text += " · " + values.join(", ");
        if (fromTable())
            text += " · " + unit_->currentText();
    }
    return text;
}

const QVector<double> &PredictionPage::outputValues() const {
    if (view_->currentIndex() == Shells)
        return dabax_.shells.at(shell_->currentIndex()).structureFactor;
    if (view_->currentIndex() == CountRate)
        return rate_;
    if (!fromTable()) {
        if (component_->currentIndex() == 2)
            return dabax_.core;
        if (component_->currentIndex() == 3)
            return dabax_.valence;
    }
    return section().values;
}

void PredictionPage::refreshTarget() {
    const bool ready = hasResult();
    export_->setEnabled(ready);
    add_->setEnabled(ready);
    name_->setPlaceholderText(ready ? spectrumName() + " · " + outputTitle() : tr("按所选谱线自动命名"));
    add_->setToolTip(ready ? tr("加入完整谱线 %1，保留所有能量点。").arg(displayName()) : tr("请先完成预测。"));
    if (ready)
        UiTheme::setStatus(status_, tr("比较与导出 · %1 · %2 个能量点").arg(outputTitle()).arg(section().energyEv.size()),
                           UiTheme::Tone::Ready);
    else if (!busy_ && fromTable() && !imported_.energyEv.isEmpty())
        UiTheme::setStatus(status_, tr("已显示输入截面。填写实验条件后点击「预测」，或取消勾选「计算计数率」使用原截面。"));
}

void PredictionPage::showError(const QString &message) {
    UiTheme::setStatus(status_, message, UiTheme::Tone::Error);
}

void PredictionPage::exportSpectrum() {
    if (!hasResult())
        return;
    const auto folder = fromTable() ? QFileInfo(filePath_).absolutePath() : QDir::homePath();
    auto stem = displayName().left(110);
    stem.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|\x00-\x1F])")), "_");
    const auto path = SavePaths::manualFile(this, tr("导出谱"), tr("表格 (*.tsv)"),
                                             QDir(folder).filePath(stem + ".tsv"), "tsv");
    if (path.isEmpty())
        return;
    if (!filePath_.isEmpty() && QFileInfo(path) == QFileInfo(filePath_)) {
        showError(tr("请选择与截面文件不同的导出路径。"));
        return;
    }
    try {
        writeSpectrum(path, section().energyEv, outputValues());
        UiTheme::setStatus(status_, tr("谱已导出 · %1").arg(QDir::toNativeSeparators(path)), UiTheme::Tone::Ready);
    } catch (const QString &error) {
        showError(error);
    }
}

QJsonObject PredictionPage::state() const {
    QJsonObject settings{{"source", fromTable() ? "file" : "dabax"}, {"composition", composition_->text()},
                         {"counts", counts_->isChecked()}, {"unit", unit_->currentIndex()},
                         {"name", name_->text()}, {"calculated", hasResult()}, {"view", view_->currentIndex()},
                         {"shell", shell_->currentIndex()}, {"component", component_->currentIndex()}};
    for (const auto *spin : parameters_)
        settings[spin->objectName()] = spin->value();
    for (const auto *edit : factors_)
        settings[edit->objectName()] = edit->text();
    if (!imported_.energyEv.isEmpty()) {
        // Keep the original table with the project. The path is a label, never a restore dependency.
        QJsonArray energy, values;
        for (qsizetype i = 0; i < imported_.energyEv.size(); ++i) {
            energy.append(imported_.energyEv[i]);
            values.append(imported_.values[i]);
        }
        settings["table"] = QJsonObject{{"source_path", filePath_}, {"energy_ev", energy}, {"values", values}};
    }
    return settings;
}

void PredictionPage::restore(const QJsonObject &settings) {
    const QScopedValueRollback<bool> loading(restoring_, true);
    imported_ = {};
    dabax_ = {};
    rate_.clear();
    view_->setCurrentIndex(Sections);
    shell_->clear();
    component_->setCurrentIndex(0);
    source_->setCurrentIndex(settings["source"] == QStringLiteral("file") ? File : Dabax);
    composition_->setText(settings["composition"].toString("C:1"));
    for (auto *spin : parameters_)
        spin->setValue(settings[spin->objectName()].toDouble(spin->value()));
    for (auto *edit : factors_)
        edit->setText(settings[edit->objectName()].toString(edit->text()));
    counts_->setChecked(settings["counts"].toBool());
    unit_->setCurrentIndex(settings["unit"].toInt() == 1 ? 1 : 0);
    name_->setText(settings["name"].toString());
    const auto table = settings["table"].toObject();
    filePath_ = table["source_path"].toString();
    imported_.energyEv.reserve(table["energy_ev"].toArray().size());
    imported_.values.reserve(table["values"].toArray().size());
    for (const auto &value : table["energy_ev"].toArray())
        imported_.energyEv.append(value.toDouble());
    for (const auto &value : table["values"].toArray())
        imported_.values.append(value.toDouble());
    updateSource();
    if (settings.isEmpty() || (settings["calculated"].toBool() && (!fromTable() || counts_->isChecked())))
        run(true, settings["view"].toInt(), settings["shell"].toInt(), settings["component"].toInt());
    else
        refresh();
}

void PredictionPage::validateState(const QJsonObject &settings) {
    if (!settings.contains("table"))
        return;
    const auto table = settings["table"].toObject();
    const auto energy = table["energy_ev"].toArray(), values = table["values"].toArray();
    const auto invalid = [] { throw std::runtime_error(tr("项目内的预测截面表无效。").toStdString()); };
    if (energy.size() < 2 || values.size() != energy.size() ||
        !std::isfinite(energy.last().toDouble() - energy.first().toDouble()))
        invalid();
    for (qsizetype i = 0; i < energy.size(); ++i)
        if (!energy[i].isDouble() || !values[i].isDouble() || !std::isfinite(energy[i].toDouble()) ||
            !std::isfinite(values[i].toDouble()) || values[i].toDouble() < 0. ||
            (i > 0 && energy[i].toDouble() <= energy[i - 1].toDouble()))
            invalid();
}
} // namespace prediction
