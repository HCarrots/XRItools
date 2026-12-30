#include "ProjectWindow.h"
#include "ProjectWindowUi.h"
#include "Export.h"
#include "UiTheme.h"

#include <QDir>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <algorithm>
#include <cmath>
#include <QFileDialog>
#include <QFileInfo>
#include <QPainter>
#include <QProgressBar>
#include <QSet>
#include <QTimer>

namespace compare {
namespace {
class FigurePreview final : public QWidget {
public:
    explicit FigurePreview(QWidget *parent) : QWidget(parent), chart_(this) {
        chart_.hide();
        setMinimumSize(330, 280);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    bool refresh(const EnergyGroup &entry, const RootCanvas &source, QSizeF logical) {
        chart_.setData(entry, source.curves());
        chart_.setView(source.view());
        size_ = logical;
        update();
        return chart_.legendFits(logical);
    }

    bool titleFits() const { return chart_.titleFits(size_); }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor("#e5eaf0"));
        if (size_.isEmpty())
            return;
        const double zoom = std::min((width() - 28) / size_.width(), (height() - 28) / size_.height());
        const QSizeF sheet = size_ * zoom;
        const QPointF origin((width() - sheet.width()) / 2, (height() - sheet.height()) / 2);
        painter.fillRect(QRectF(origin + QPointF(2, 3), sheet), QColor("#c4cdd7"));
        painter.translate(origin);
        painter.scale(zoom, zoom);
        painter.setClipRect(QRectF(QPointF{}, size_));
        chart_.paintFigure(painter, size_);
    }

private:
    RootCanvas chart_;
    QSizeF size_;
};
} // namespace

bool ProjectWindow::configureFigure(EnergyGroup &entry) {
    using namespace ui;
    QDialog dialog(this);
    dialog.setObjectName("ExportFigureDialog");
    dialog.setWindowTitle(tr("导出当前能区图像"));
    dialog.resize(QSize(1040, 610).boundedTo(window()->size() - QSize(36, 56)));
    auto *layout = new QVBoxLayout(&dialog);
    auto *row = new QHBoxLayout;
    layout->addLayout(row, 1);
    auto *preview = named(new FigurePreview(&dialog), "ExportFigurePreview");
    row->addWidget(preview, 1);
    auto *side = new QWidget(&dialog);
    side->setMinimumWidth(254);
    side->setMaximumWidth(320);
    row->addWidget(side);
    auto *options = new QVBoxLayout(side);
    options->setContentsMargins(4, 0, 0, 0);
    auto *paper = new QGroupBox(tr("图幅与分辨率"), side);
    options->addWidget(paper);
    auto *paperForm = new QFormLayout(paper);
    paperForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *preset = named(new QComboBox(paper), "FigurePreset");
    preset->addItems({tr("自定义"), tr("单栏"), tr("双栏"), tr("宽屏演示")});
    paperForm->addRow(tr("预设"), preset);
    const auto field = [](QWidget *parent, const char *id, double lo, double hi,
                          double value, double step, const QString &suffix) {
        auto *spin = number(parent, id, lo, hi, 2);
        spin->setValue(value);
        spin->setSingleStep(step);
        spin->setSuffix(suffix);
        return spin;
    };
    const auto initial = figureSize(entry.widthMm, entry.figure);
    auto *w = field(paper, "ExportWidth", 30, 400, initial.mm.width(), 1, " mm");
    auto *h = field(paper, "ExportHeight", 30, 400, initial.mm.height(), 1, " mm");
    auto *dpi = named(new QSpinBox(paper), "ExportDpi");
    dpi->setRange(72, 600);
    dpi->setValue(entry.figure.dpi);
    dpi->setSingleStep(50);
    dpi->setSuffix(" dpi");
    dpi->setKeyboardTracking(false);
    paperForm->addRow(tr("图宽"), w);
    paperForm->addRow(tr("图高"), h);
    paperForm->addRow(tr("分辨率"), dpi);
    auto *pixels = named(new QLabel(paper), "ExportPixels");
    paperForm->addRow(pixels);

    auto *design = new QGroupBox(tr("图中文字与线条"), side);
    options->addWidget(design);
    auto *style = new QFormLayout(design);
    style->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *titleField = named(new QLineEdit(design), "ExportTitle");
    titleField->setClearButtonEnabled(true);
    titleField->setPlaceholderText(automaticFigureTitle(entry));
    titleField->setText(entry.figure.title);
    titleField->setToolTip(tr("用于屏幕和导出的英文标题。清空可恢复自动标题，能区名称不变。"));
    auto *fontSize = field(design, "ExportFont", 6, 24, entry.figure.fontPt, .5, " pt");
    auto *line = field(design, "ExportLineScale", .25, 4, entry.figure.lineScale, .1, " ×");
    auto *legend = named(new QComboBox(design), "ExportLegend");
    legend->addItems({tr("图外下方"), tr("图外右侧"), tr("图内左上"), tr("图内右上"), tr("隐藏")});
    legend->setCurrentIndex(int(entry.figure.legend));
    auto *caption = named(new QCheckBox(tr("显示归一化说明"), design), "ExportCaption");
    caption->setChecked(entry.figure.caption);
    style->addRow(tr("英文标题"), titleField);
    style->addRow(tr("刻度字号"), fontSize);
    style->addRow(tr("线宽倍数"), line);
    style->addRow(tr("图例"), legend);
    style->addRow(caption);
    auto *note = named(new QLabel(side), "ExportLayoutNote");
    note->setWordWrap(true);
    options->addWidget(note);
    options->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    auto *accept = named(buttons->addButton(tr("保存为…"), QDialogButtonBox::AcceptRole), "ExportSaveAs");
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const auto refresh = [&] {
        entry.widthMm = w->value();
        auto &figure = entry.figure;
        figure.heightMm = std::abs(h->value() - w->value() * .7) < .005 ? 0 : h->value();
        figure.fontPt = fontSize->value();
        figure.lineScale = line->value();
        figure.dpi = dpi->value();
        figure.legend = LegendPosition(legend->currentIndex());
        figure.caption = caption->isChecked();
        figure.title = titleField->text().simplified();
        const auto dimensions = figureSize(entry.widthMm, figure);
        pixels->setText(QStringLiteral("PNG   %1 × %2 px").arg(dimensions.pixels.width()).arg(dimensions.pixels.height()));
        const bool fits = preview->refresh(entry, *canvas_, dimensions.readable() ? dimensions.logical : QSizeF{});
        const bool english = validFigureText(figure.title);
        const bool titleFits = dimensions.readable() && preview->titleFits();
        accept->setEnabled(english && titleFits);
        UiTheme::setTone(note, !accept->isEnabled() || !fits ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
        note->setText(!english ? tr("标题请用英文，或清空以自动命名。")
            : !dimensions.readable() ? tr("图幅太小，请增大图宽、图高或减小字号。")
            : !titleFits ? tr("标题过长。请缩短英文标题、增大图宽或减小字号。")
            : !fits ? tr("图例未完整显示。可增大图幅、调整图例位置或缩短英文图例。")
                    : tr("图中标注使用英文。导出成功后，此能区会记住这些设置。"));
    };
    const auto selectPreset = [&] {
        const auto matches = [&](double a, double b) { return w->value() == a && h->value() == b; };
        preset->setCurrentIndex(matches(86.36, 60.45) ? 1 : matches(177.8, 124.46) ? 2
            : matches(254., 142.88) ? 3 : 0);
    };
    connect(preset, &QComboBox::activated, &dialog, [=](int index) {
        if (!index)
            return;
        const QSignalBlocker blockW(w), blockH(h), blockFont(fontSize);
        w->setValue(index == 1 ? 86.36 : index == 2 ? 177.8 : 254.);
        h->setValue(index == 1 ? 60.45 : index == 2 ? 124.46 : 142.88);
        fontSize->setValue(index == 1 ? 8 : index == 2 ? 10 : 12);
        refresh();
    });
    for (auto *spin : {w, h}) {
        connect(spin, &QDoubleSpinBox::valueChanged, &dialog, selectPreset);
        connect(spin, &QDoubleSpinBox::valueChanged, &dialog, refresh);
    }
    for (auto *spin : {fontSize, line})
        connect(spin, &QDoubleSpinBox::valueChanged, &dialog, refresh);
    connect(dpi, &QSpinBox::valueChanged, &dialog, refresh);
    connect(titleField, &QLineEdit::textChanged, &dialog, refresh);
    connect(legend, &QComboBox::currentIndexChanged, &dialog, refresh);
    connect(caption, &QCheckBox::toggled, &dialog, refresh);
    selectPreset();
    refresh();
    return dialog.exec() == QDialog::Accepted;
}

void ProjectWindow::exportCurrent(ExportScope scope, std::optional<ExportFormat> batchFormat) {
    const auto *active = group();
    if (!active || busy_)
        return;
    const bool all = scope == ExportScope::Groups;
    const bool overview = scope == ExportScope::Overview;
    const bool table = scope == ExportScope::Data;
    if (all && !batchFormat) {
        auto *popup = new QWidget(this, Qt::Popup);
        popup->setAttribute(Qt::WA_DeleteOnClose);
        auto *form = new QFormLayout(popup);
        auto *formats = new QComboBox(popup);
        formats->setObjectName("BatchExportFormat");
        formats->addItems({tr("选择格式"), "PNG", "SVG", "PDF", "TSV"});
        form->addRow(tr("格式"), formats);
        connect(formats, &QComboBox::activated, popup, [this, popup](int index) {
            if (index <= 0)
                return;
            popup->close();
            QTimer::singleShot(0, this, [this, index] {
                exportCurrent(ExportScope::Groups, ExportFormat(index - 1));
            });
        });
        popup->adjustSize();
        popup->move(exportButton_->mapToGlobal(QPoint(exportButton_->width() - popup->width(), exportButton_->height())));
        popup->show();
        formats->setFocus();
        return;
    }
    const auto directory = embedded_ && QFileInfo(hostFolder_).isDir() ? hostFolder_ :
                           path_.isEmpty() ? QDir::homePath() : QFileInfo(path_).absolutePath();
    const auto base = exportBaseName(project_->name);
    const auto stem = [&base](const EnergyGroup &entry) { return base + '_' + exportBaseName(entry.name); };
    const QStringList filters{QStringLiteral("PNG (*.png)"), QStringLiteral("SVG (*.svg)"), QStringLiteral("PDF (*.pdf)"),
                              QStringLiteral("TSV (*.tsv)")};
    const QStringList extensions{"png", "svg", "pdf", "tsv"};
    QString destination;
    ExportFormat format = batchFormat.value_or(table ? ExportFormat::Tsv : ExportFormat::Png);
    QList<EnergyGroup> groups;
    if (all) {
        const auto selected = selectedGroups();
        for (const auto &entry : std::as_const(project_->groups))
            if (selected.size() < 2 || selected.contains(entry.id))
                groups.append(entry);
        destination = QFileDialog::getExistingDirectory(this, tr("选择导出目录"), directory);
    } else {
        groups = overview ? project_->groups : QList<EnergyGroup>{*active};
        if (scope == ExportScope::Image && !configureFigure(groups.first()))
            return;
        QFileDialog dialog(this, tr("保存导出"), directory);
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setFileMode(QFileDialog::AnyFile);
        dialog.setNameFilters(table ? QStringList{filters[3]} : filters.mid(0, 3));
        dialog.setDefaultSuffix(table ? "tsv" : "png");
        connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog, &filters, &extensions](const QString &selected) {
            const int index = int(filters.indexOf(selected));
            if (index >= 0)
                dialog.setDefaultSuffix(extensions[index]);
        });
        dialog.selectFile(overview ? base + "_overview" : stem(*active));
        if (dialog.exec() != QDialog::Accepted)
            return;
        destination = dialog.selectedFiles().value(0);
        const QFileInfo file(destination);
        const int actual = int(extensions.indexOf(file.suffix().toLower()));
        const int chosen = int(filters.indexOf(dialog.selectedNameFilter()));
        format = table ? ExportFormat::Tsv : actual >= 0 && actual < 3 ? ExportFormat(actual)
                                                                      : ExportFormat(std::clamp(chosen, 0, 2));
        const QString expected = extensions[int(format)];
        if (file.suffix().compare(expected, Qt::CaseInsensitive) != 0)
            destination += '.' + expected;
    }
    if (destination.isEmpty())
        return;

    working(true, tr("正在导出…"));
    progress_->show();
    progress_->repaint();
    QTimer::singleShot(0, this, [this, all, overview, destination, groups, format, extensions, stemBase = base] {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        QStringList errors;
        if (overview) {
            QString error;
            if (!exportOverview(destination, format, groups, files_, error))
                errors.append(error);
        } else {
            QSet<QString> used;
            for (const auto &entry : groups) {
                auto output = destination;
                if (all) {
                    const auto prefix = stemBase + '_' + exportBaseName(entry.name);
                    auto suggestion = prefix;
                    int suffix = 2;
                    while (used.contains(suggestion.toCaseFolded()) ||
                           QFileInfo::exists(QDir(destination).filePath(suggestion + '.' + extensions[int(format)])))
                        suggestion = prefix + '_' + QString::number(suffix++);
                    used.insert(suggestion.toCaseFolded());
                    output = QDir(destination).filePath(suggestion + '.' + extensions[int(format)]);
                }
                RootCanvas chart;
                chart.setData(entry, prepare(entry, files_));
                if (!all)
                    chart.setView(sessions_.value(entry.id).view);
                QString error;
                if (!exportGroup(output, format, entry.widthMm, entry, chart, error))
                    errors.append(tr("%1：%2").arg(QFileInfo(output).fileName(), error));
            }
        }
        QApplication::restoreOverrideCursor();
        working(false);
        if (errors.isEmpty() && !all && !overview && format != ExportFormat::Tsv
            && group() && group()->id == groups.first().id) {
            const auto &image = groups.first();
            if (group()->widthMm != image.widthMm || !(group()->figure == image.figure))
                updateGroup("exportFigure", [&image](EnergyGroup &entry) {
                    entry.widthMm = image.widthMm;
                    entry.figure = image.figure;
                });
        }
        feedback(errors.isEmpty() ? tr("导出完成") : tr("导出失败：%1").arg(errors.join(" · ")), !errors.isEmpty());
    });
}
} // namespace compare
