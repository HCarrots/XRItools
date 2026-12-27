#include "ProjectWindow.h"
#include "Export.h"

#include <QDir>
#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QToolButton>
#include <algorithm>
#include <QFileDialog>
#include <QFileInfo>
#include <QPainter>
#include <QProgressBar>
#include <QSet>
#include <QTimer>

namespace compare {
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
        feedback(errors.isEmpty() ? tr("导出完成") : tr("导出失败：%1").arg(errors.join(" · ")), !errors.isEmpty());
    });
}
} // namespace compare
