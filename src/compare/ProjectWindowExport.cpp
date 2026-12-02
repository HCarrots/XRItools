#include "ProjectWindow.h"
#include "Export.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QMessageBox>
#include <QSet>

namespace compare {
void ProjectWindow::exportCurrent(bool all) {
    const auto *active = group();
    if (!active)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(all ? tr("导出全部组") : tr("导出当前组"));
    auto *layout = new QFormLayout(&dialog);
    auto *format = new QComboBox(&dialog);
    format->addItems({"PNG · 300 dpi", "SVG", "PDF", "TSV"});
    layout->addRow(tr("格式"), format);
    auto *width = new QComboBox(&dialog);
    width->addItem(all ? tr("使用各组设置") : tr("组设置 · %1 mm").arg(active->widthMm), 0.0);
    width->addItem(tr("单栏 · 3.4 in"), 86.36);
    width->addItem(tr("双栏 · 7 in"), 177.8);
    layout->addRow(tr("图宽"), width);
    connect(format, &QComboBox::currentIndexChanged, width,
            [width](int index) { width->setEnabled(index != int(ExportFormat::Tsv)); });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const auto outputFormat = ExportFormat(format->currentIndex());
    const auto widthMm = width->currentData().toDouble();
    static const QStringList extensions{"png", "svg", "pdf", "tsv"};
    const auto extension = extensions[int(outputFormat)];
    const auto prefix = exportBaseName(project_->name);
    const auto stem = [&](const EnergyGroup &entry) { return prefix + '_' + exportBaseName(entry.name); };
    const auto suggestion = path_.isEmpty() ? QDir::homePath() : QFileInfo(path_).absolutePath();

    QStringList outputs;
    if (all) {
        const auto directory = QFileDialog::getExistingDirectory(this, tr("选择导出目录"), suggestion);
        if (directory.isEmpty())
            return;
        QSet<QString> used;
        int existing = 0;
        for (const auto &entry : project_->groups) {
            const auto base = stem(entry);
            auto name = base;
            for (int suffix = 2; used.contains(name.toCaseFolded()); ++suffix)
                name = base + '_' + QString::number(suffix);
            used.insert(name.toCaseFolded());
            const auto path = QDir(directory).filePath(name + '.' + extension);
            existing += QFileInfo::exists(path);
            outputs.append(path);
        }
        if (existing && QMessageBox::question(this, tr("确认覆盖"),
            tr("替换导出目录中已有的 %1 个文件？").arg(existing), QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel) != QMessageBox::Yes)
            return;
    } else {
        auto path = QFileDialog::getSaveFileName(this, tr("保存导出"),
            QDir(suggestion).filePath(stem(*active) + '.' + extension),
            QStringLiteral("%1 (*.%2)").arg(extension.toUpper(), extension));
        if (path.isEmpty())
            return;
        if (!path.endsWith('.' + extension, Qt::CaseInsensitive)) {
            path += '.' + extension;
            if (QFileInfo::exists(path) && QMessageBox::question(this, tr("确认覆盖"),
                tr("替换 %1？").arg(QFileInfo(path).fileName()), QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Cancel) != QMessageBox::Yes)
                return;
        }
        outputs.append(path);
    }

    QStringList errors;
    for (qsizetype i = 0; i < outputs.size(); ++i) {
        const auto &entry = all ? project_->groups[i] : *active;
        const auto save = [&](const EnergyGroup &group, const RootCanvas &canvas) {
            QString error;
            if (!exportGroup(outputs[i], outputFormat, widthMm > 0 ? widthMm : group.widthMm, group, canvas, error))
                errors.append(QStringLiteral("%1：%2").arg(QFileInfo(outputs[i]).fileName(), error));
        };
        if (!all) {
            save(entry, *canvas_);
            continue;
        }
        // Re-evaluate sources for every group. These settings are independent of the active canvas.
        auto ready = entry;
        resolveWindow(ready);
        RootCanvas canvas;
        canvas.setData(ready, prepare(ready, files_));
        save(ready, canvas);
    }
    if (!errors.isEmpty())
        QMessageBox::critical(this, tr("导出失败"), errors.join('\n'));
}
} // namespace compare
