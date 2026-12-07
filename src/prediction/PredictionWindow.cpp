#include "PredictionWindow.h"
#include "Save.h"
#include "UiTheme.h"
#include "compare/RootCanvas.h"
#include "compare/RootStyle.h"

#include <QComboBox>
#include <QDir>
#include <QDoubleValidator>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QToolButton>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace prediction {
namespace {
QLabel *label(QWidget *parent, bool bold = false) {
    auto *widget = new QLabel(parent);
    widget->setTextFormat(Qt::PlainText);
    if (bold) {
        auto font = widget->font();
        font.setBold(true);
        widget->setFont(font);
    }
    return widget;
}

QToolButton *button(QWidget *parent, const char *name, const QString &icon) {
    auto *widget = new QToolButton(parent);
    widget->setObjectName(QString::fromLatin1(name));
    widget->setIcon(QIcon(":/assets/lucide/" + icon + ".svg"));
    widget->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    return widget;
}

bool isFileDrop(const QMimeData *data) {
    const auto urls = data->urls();
    return urls.size() == 1 && urls.first().isLocalFile() && QFileInfo(urls.first().toLocalFile()).isFile();
}
}

PredictionWindow::PredictionWindow(const QString &language) {
    resize(1280, 800);
    setMinimumSize(1024, 640);
    setAcceptDrops(true);
    setWindowIcon(QIcon(":/assets/xri.png"));
    auto *body = new QWidget(this);
    setCentralWidget(body);
    auto *layout = new QVBoxLayout(body);

    auto *commands = new QHBoxLayout;
    open_ = button(body, "OpenCrossSection", "folder-open");
    predict_ = button(body, "PredictSpectrum", "play");
    export_ = button(body, "ExportSpectrum", "download");
    languageChoice_ = new QComboBox(body);
    languageChoice_->setObjectName("PredictionLanguage");
    languageChoice_->addItem(QStringLiteral("简体中文"), QStringLiteral("zh_CN"));
    languageChoice_->addItem(QStringLiteral("English"), QStringLiteral("en"));
    languageChoice_->setCurrentIndex(language == "en" ? 1 : 0);
    commands->addWidget(open_);
    commands->addWidget(predict_);
    commands->addWidget(export_);
    commands->addStretch();
    commands->addWidget(languageChoice_);
    layout->addLayout(commands);
    UiTheme::setTone(predict_, UiTheme::Tone::Ready);
    open_->setShortcut(QKeySequence::Open);
    predict_->setShortcut(QKeySequence("Ctrl+Return"));
    export_->setShortcut(QKeySequence::Save);

    auto *splitter = new QSplitter(Qt::Horizontal, body);
    layout->addWidget(splitter, 1);
    auto *sourcePanel = new QWidget(splitter);
    auto *sourceLayout = new QVBoxLayout(sourcePanel);
    sourceTitle_ = label(sourcePanel, true);
    sourceMode_ = new QComboBox(sourcePanel);
    sourceMode_->setObjectName("CrossSectionSource");
    sourceMode_->addItems({QString{}, QStringLiteral("DABAX")});
    sourceLayout->addWidget(sourceTitle_);
    sourceLayout->addWidget(sourceMode_);
    sourcePages_ = new QStackedWidget(sourcePanel);
    sourceLayout->addWidget(sourcePages_);
    auto *filePanel = new QWidget(sourcePages_);
    auto *fileLayout = new QVBoxLayout(filePanel);
    sourceName_ = label(filePanel);
    sourceRange_ = label(sourcePanel);
    for (auto *info : {sourceName_, sourceRange_}) {
        info->setWordWrap(true);
        info->setTextInteractionFlags(Qt::TextSelectableByMouse);
        info->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    fileLayout->addWidget(sourceName_);
    fileLayout->addStretch();
    sourcePages_->addWidget(filePanel);
    sourcePages_->addWidget(createDabaxPanel(sourcePages_));
    sourceLayout->addWidget(sourceRange_);
    sourceLayout->addStretch();

    auto *work = new QWidget(splitter);
    auto *workLayout = new QVBoxLayout(work);
    axisMode_ = new QComboBox(work);
    axisMode_->setObjectName("PredictionPlotMode");
    axisMode_->addItems({QString{}, QString{}, QString{}});
    shellChoice_ = new QComboBox(work);
    shellChoice_->setObjectName("DabaxShell");
    auto *plotControls = new QHBoxLayout;
    plotControls->addWidget(axisMode_);
    plotControls->addWidget(shellChoice_);
    plotControls->addStretch();
    workLayout->addLayout(plotControls);
    pages_ = new QStackedWidget(work);
    empty_ = label(pages_);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setWordWrap(true);
    pages_->addWidget(empty_);
    canvas_ = new compare::RootCanvas(pages_);
    canvas_->setObjectName("PredictionPlot");
    pages_->addWidget(canvas_);
    workLayout->addWidget(pages_, 1);

    auto *scroll = new QScrollArea(splitter);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *inspector = new QWidget(scroll);
    scroll->setWidget(inspector);
    auto *inspectorLayout = new QVBoxLayout(inspector);
    parameterTitle_ = label(inspector, true);
    inspectorLayout->addWidget(parameterTitle_);
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    unit_ = new QComboBox(inspector);
    unit_->setObjectName("CrossSectionUnit");
    unit_->addItems({QStringLiteral("cm²/(sr·eV)"), QStringLiteral("barn/(sr·eV)")});
    unitLabel_ = label(inspector);
    unitLabel_->setBuddy(unit_);
    form->addRow(unitLabel_, unit_);
    constexpr const char *ids[] = {"IncidentFlux", "SolidAngle", "EnergyBandwidth", "NumberDensity",
                                   "Thickness", "SampleFactor", "Reflectivity", "DetectorEfficiency"};
    for (qsizetype i = 0; i < FactorCount; ++i) {
        auto *field = new QLineEdit(inspector);
        field->setObjectName(QString::fromLatin1(ids[i]));
        auto *validator = new QDoubleValidator(field);
        auto locale = QLocale::c();
        locale.setNumberOptions(QLocale::RejectGroupSeparator);
        validator->setLocale(locale);
        validator->setBottom(0.);
        field->setValidator(validator);
        if (i >= SampleFactor)
            field->setText(QStringLiteral("1"));
        auto *caption = label(inspector);
        caption->setBuddy(field);
        factors_[i] = field;
        factorLabels_[i] = caption;
        form->addRow(caption, field);
        connect(field, &QLineEdit::textChanged, this, &PredictionWindow::invalidate);
        connect(field, &QLineEdit::returnPressed, this, &PredictionWindow::runPrediction);
    }
    inspectorLayout->addLayout(form);
    inspectorLayout->addStretch();
    splitter->setStretchFactor(1, 1);
    splitter->setCollapsible(1, false);
    splitter->setSizes({260, 660, 320});

    status_ = label(this);
    statusBar()->addWidget(status_, 1);
    connect(open_, &QToolButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("导入截面谱"), source_);
        if (!path.isEmpty())
            loadCrossSection(path);
    });
    connect(predict_, &QToolButton::clicked, this, &PredictionWindow::runPrediction);
    connect(export_, &QToolButton::clicked, this, &PredictionWindow::exportSpectrum);
    connect(axisMode_, &QComboBox::currentIndexChanged, this, &PredictionWindow::refreshPlot);
    connect(shellChoice_, &QComboBox::currentIndexChanged, this, &PredictionWindow::refreshPlot);
    connect(sourceMode_, &QComboBox::currentIndexChanged, this, &PredictionWindow::sourceChanged);
    connect(unit_, &QComboBox::currentIndexChanged, this, &PredictionWindow::invalidate);
    connect(languageChoice_, &QComboBox::currentIndexChanged, this, [this] {
        emit languageRequested(languageChoice_->currentData().toString());
    });
    retranslate();
}

QWidget *PredictionWindow::createDabaxPanel(QWidget *parent) {
    auto *panel = new QWidget(parent);
    auto *form = new QFormLayout(panel);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    composition_ = new QLineEdit(QStringLiteral("C:1"), panel);
    composition_->setObjectName("DabaxComposition");
    composition_->setMinimumWidth(40);
    compositionLabel_ = label(panel);
    compositionLabel_->setBuddy(composition_);
    form->addRow(compositionLabel_, composition_);
    connect(composition_, &QLineEdit::textChanged, this, &PredictionWindow::invalidate);

    struct Field { const char *id; double min, max, initial; int decimals; };
    const std::array<Field, DabaxFieldCount> fields{{
        {"DabaxAnalyzer", .01, 1000., 9.68, 4}, {"DabaxAngle", .01, 180., 35., 3},
        {"DabaxFirst", 0., 100000., 0., 3}, {"DabaxLast", .001, 100000., 700., 3},
        {"DabaxStep", .001, 10000., .5, 3}, {"DabaxCutoff", 0., 100000., 20., 3},
        {"DabaxPolarization", 0., 100., 100., 2}
    }};
    for (qsizetype i = 0; i < DabaxFieldCount; ++i) {
        const auto &field = fields[i];
        auto *spin = new QDoubleSpinBox(panel);
        spin->setObjectName(QString::fromLatin1(field.id));
        spin->setDecimals(field.decimals);
        spin->setRange(field.min, field.max);
        spin->setValue(field.initial);
        spin->setKeyboardTracking(false);
        spin->setGroupSeparatorShown(false);
        auto *caption = label(panel);
        caption->setBuddy(spin);
        form->addRow(caption, spin);
        dabaxFields_[i] = spin;
        dabaxLabels_[i] = caption;
        connect(spin, &QDoubleSpinBox::valueChanged, this, &PredictionWindow::invalidate);
    }
    return panel;
}

void PredictionWindow::sourceChanged() {
    const int mode = sourceMode_->currentIndex();
    sourcePages_->setCurrentIndex(mode == File ? 0 : 1);
    invalidate();
}

void PredictionWindow::retranslate() {
    setWindowTitle(QStringLiteral("XRIPrediction"));
    open_->setText(tr("导入截面"));
    predict_->setText(tr("预测"));
    export_->setText(tr("导出谱"));
    sourceTitle_->setText(tr("截面来源"));
    sourceMode_->setItemText(File, tr("截面文件"));
    sourceMode_->setAccessibleName(sourceTitle_->text());
    compositionLabel_->setText(tr("原子配比"));
    composition_->setToolTip(tr("按每个散射单元输入元素和计量数，例如 C:2, H:4, O:2。"));
    parameterTitle_->setText(tr("预测参数"));
    unitLabel_->setText(tr("截面单位"));
    languageChoice_->setAccessibleName(tr("界面语言"));
    axisMode_->setAccessibleName(tr("谱图类型"));
    axisMode_->setItemText(0, tr("截面谱"));
    axisMode_->setItemText(1, tr("预测谱"));
    axisMode_->setItemText(Shells, tr("分壳层"));
    shellChoice_->setAccessibleName(tr("壳层"));
    const std::array<QString, DabaxFieldCount> labels{
        tr("分析器 (keV)"), tr("散射角 2θ (°)"), tr("起始能损 (eV)"), tr("结束能损 (eV)"),
        tr("步长 (eV)"), tr("价电子阈值 (eV)"), tr("垂直偏振 (%)")};
    for (qsizetype i = 0; i < DabaxFieldCount; ++i)
        dabaxLabels_[i]->setText(labels[i]);
    dabaxFields_[Polarization]->setToolTip(tr("电场垂直于散射面的强度占比。"));
    const std::array<QString, FactorCount> captions{
        tr("I₀（光子/s）"), tr("ΔΩ（sr）"), tr("Δω₂（eV）"), tr("ρ（cm⁻³）"),
        tr("d（cm）"), QStringLiteral("aᵣ/ₜ"), QStringLiteral("R"), QStringLiteral("D")};
    const std::array<QString, FactorCount> tips{
        tr("样品处的入射光子率。"), tr("对应截面测量方向的接收立体角。"),
        tr("分析系统的能量接受带宽。"), tr("散射单元数密度，应与截面的每原子或每分子基准一致。"),
        tr("样品厚度。"), tr("反射或透射几何的样品因子。"), tr("分析器反射因子。"), tr("探测效率。")};
    for (qsizetype i = 0; i < FactorCount; ++i) {
        factorLabels_[i]->setText(captions[i]);
        factors_[i]->setToolTip(tips[i]);
        factors_[i]->setAccessibleName(captions[i]);
    }
    refreshPlot();
}

void PredictionWindow::loadCrossSection(const QString &path) {
    try {
        imported_ = readCrossSection(path);
        source_ = QFileInfo(path).absoluteFilePath();
        const QSignalBlocker block(sourceMode_);
        sourceMode_->setCurrentIndex(File);
        sourceChanged();
    } catch (const QString &error) {
        showError(error);
    }
}

void PredictionWindow::invalidate() {
    rate_.clear();
    dabax_ = {};
    crossSection_ = sourceMode_->currentIndex() == File ? imported_ : CrossSection{};
    const QSignalBlocker block(axisMode_);
    axisMode_->setCurrentIndex(CrossSections);
    const QSignalBlocker shellBlock(shellChoice_);
    shellChoice_->clear();
    refreshPlot();
}

void PredictionWindow::runPrediction() {
    const int mode = sourceMode_->currentIndex();
    if (mode == File && source_.isEmpty())
        return;
    const bool crossSectionOnly = mode == Dabax && std::all_of(factors_.cbegin(), factors_.cbegin() + SampleFactor,
        [](const QLineEdit *field) { return field->text().isEmpty(); });
    Factors values{};
    for (qsizetype i = 0; !crossSectionOnly && i < FactorCount; ++i) {
        bool ok = false;
        values[i] = factors_[i]->text().toDouble(&ok);
        if (!ok || !factors_[i]->hasAcceptableInput() || !std::isfinite(values[i])
            || (i == Bandwidth && values[i] <= 0.)) {
            factors_[i]->setFocus();
            showError(tr("请填写有效的参数 %1。").arg(factorLabels_[i]->text()));
            return;
        }
    }
    try {
        if (mode == File) {
            rate_ = predict(crossSection_, values, static_cast<CrossSectionUnit>(unit_->currentIndex()));
        } else {
            const auto value = [&](DabaxField field) { return dabaxFields_[field]->value(); };
            const DabaxInput input{composition_->text(),
                                   value(Analyzer), value(Angle), value(First), value(Last), value(Step),
                                   value(Cutoff), value(Polarization) / 100.};
            auto spectrum = predictDabax(input);
            rate_ = crossSectionOnly ? QVector<double>{}
                : predict(spectrum.total, values, CrossSectionUnit::Barn);
            crossSection_ = spectrum.total;
            dabax_ = std::move(spectrum);
            const QSignalBlocker block(shellChoice_);
            shellChoice_->clear();
            for (const auto &shell : dabax_.shells)
                shellChoice_->addItem(QStringLiteral("%1 · %2 eV")
                    .arg(shell.info.edge.isEmpty() ? shell.id : shell.id.section(':', 0, 0) + ' ' + shell.info.edge)
                    .arg(shell.info.bindingEv, 0, 'g', 7));
            shellChoice_->setCurrentIndex(0);
        }
        const QSignalBlocker block(axisMode_);
        axisMode_->setCurrentIndex(crossSectionOnly ? CrossSections : CountRate);
        refreshPlot();
    } catch (const QString &error) {
        showError(error);
    }
}

void PredictionWindow::refreshPlot() {
    const int mode = sourceMode_->currentIndex();
    const bool hasSource = !crossSection_.energyEv.isEmpty();
    const bool hasPrediction = !rate_.isEmpty();
    const int plot = axisMode_->currentIndex();
    predict_->setEnabled(mode != File || hasSource);
    open_->setEnabled(mode == File);
    export_->setEnabled(hasPrediction || !dabax_.shells.isEmpty());
    axisMode_->setEnabled(hasPrediction || !dabax_.shells.isEmpty());
    unit_->setEnabled(mode == File);
    unitLabel_->setVisible(mode == File);
    unit_->setVisible(mode == File);
    auto *plotModes = static_cast<QStandardItemModel *>(axisMode_->model());
    plotModes->item(CountRate)->setEnabled(hasPrediction);
    plotModes->item(Shells)->setEnabled(!dabax_.shells.isEmpty());
    shellChoice_->setVisible(plot == Shells);
    sourceName_->setText(hasSource ? QFileInfo(source_).fileName() : tr("未导入"));
    sourceName_->setToolTip(QDir::toNativeSeparators(source_));
    sourceRange_->setText(hasSource ? tr("%1 点 · %2–%3 eV").arg(crossSection_.energyEv.size())
        .arg(crossSection_.energyEv.first(), 0, 'g', 9).arg(crossSection_.energyEv.last(), 0, 'g', 9) : QString{});
    UiTheme::setStatus(status_, hasPrediction ? tr("预测完成") : QString{},
                       hasPrediction ? UiTheme::Tone::Ready : UiTheme::Tone::Neutral);
    empty_->setText(mode == File ? tr("拖入截面文件，或点击「导入截面」。")
                                  : tr("设定参数后点击「预测」。"));
    pages_->setCurrentWidget(hasSource ? static_cast<QWidget *>(canvas_) : empty_);
    if (!hasSource)
        return;

    compare::EnergyGroup group;
    group.window = {crossSection_.energyEv.first(), crossSection_.energyEv.last()};
    group.plot.grid = true;
    QVector<compare::PreparedSeries> curves;
    const auto add = [&](const QString &name, const QVector<double> &values, int color) {
        compare::PreparedSeries curve;
        curve.style.displayName = name;
        curve.style.colorKey = compare::RootStyle::color(color).name();
        curve.energy = crossSection_.energyEv;
        curve.plotted = values;
        curves.append(std::move(curve));
    };
    QString yLabel;
    switch (plot) {
    case Shells:
        if (shellChoice_->currentIndex() >= 0) {
            add(shellChoice_->currentText(), dabax_.shells[shellChoice_->currentIndex()].structureFactor, 2);
            yLabel = tr("S(q, ω) (eV⁻¹)");
        }
        break;
    case CountRate:
        add(tr("预测谱"), rate_, 2);
        yLabel = tr("计数率 (counts/s)");
        break;
    default:
        add(mode == File ? tr("截面谱") : tr("总截面"), crossSection_.values, 0);
        if (mode != File) {
            add(tr("芯电子"), dabax_.core, 2);
            add(tr("价电子"), dabax_.valence, 1);
        }
        yLabel = tr("截面 (%1)").arg(mode == File ? unit_->currentText() : QStringLiteral("barn/(sr·eV)"));
        break;
    }
    canvas_->setAxisLabels(mode == File ? tr("能量 (eV)") : tr("能损 (eV)"), yLabel);
    canvas_->setData(group, std::move(curves));
}

void PredictionWindow::exportSpectrum() {
    const int mode = sourceMode_->currentIndex();
    const auto stem = mode == File ? QFileInfo(source_).completeBaseName()
        : QStringLiteral("dabax");
    const auto directory = mode == File ? QFileInfo(source_).absolutePath() : QDir::homePath();
    const QVector<double> *intensity = &rate_;
    QString suffix = QStringLiteral("_prediction.tsv");
    if (mode != File) {
        switch (axisMode_->currentIndex()) {
        case CrossSections:
            intensity = &crossSection_.values;
            suffix = QStringLiteral("_cross_section.tsv");
            break;
        case Shells: {
            const auto &shell = dabax_.shells[shellChoice_->currentIndex()];
            intensity = &shell.structureFactor;
            auto id = shell.id;
            suffix = QStringLiteral("_S_") + id.replace(':', '_') + ".tsv";
            break;
        }
        }
    }
    const auto path = SavePaths::manualFile(this, tr("导出谱"), tr("表格 (*.tsv)"),
        QDir(directory).filePath(stem + suffix), "tsv");
    if (path.isEmpty())
        return;
    if (!source_.isEmpty() && QFileInfo(path) == QFileInfo(source_)) {
        showError(tr("请选择与截面文件不同的导出路径。"));
        return;
    }
    try {
        writeSpectrum(path, crossSection_.energyEv, *intensity);
        UiTheme::setStatus(status_, tr("谱已导出"), UiTheme::Tone::Ready);
    } catch (const QString &error) {
        showError(error);
    }
}

void PredictionWindow::showError(const QString &message) {
    auto *dialog = new QMessageBox(QMessageBox::Critical, tr("谱预测失败"), message, QMessageBox::Ok, this);
    dialog->setTextFormat(Qt::PlainText);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void PredictionWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (isFileDrop(event->mimeData()))
        event->acceptProposedAction();
}

void PredictionWindow::dropEvent(QDropEvent *event) {
    if (!isFileDrop(event->mimeData()))
        return;
    event->acceptProposedAction();
    loadCrossSection(event->mimeData()->urls().first().toLocalFile());
}
} // namespace prediction
