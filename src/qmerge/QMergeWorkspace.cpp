#include "ImagingIO.h"
#include "QMergePage.h"
#include "QMergeView.h"
#include "SpectrumPlot.h"
#include "UiTheme.h"
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <algorithm>
#include <utility>

namespace {
QString number(double value, int digits = 4) {
    return std::isfinite(value) ? QString::number(value, 'f', digits) : QStringLiteral("—");
}
QTableWidgetItem *cell(QTableWidget *table, int row, int col, const QString &text,
                       const QString &tooltip = {}) {
    auto *item = new QTableWidgetItem(text);
    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
    item->setToolTip(tooltip.isEmpty() ? text : tooltip);
    if (col > 0)
        item->setTextAlignment(Qt::AlignCenter);
    table->setItem(row, col, item);
    return item;
}
void check(QTableWidgetItem *item, bool checked) {
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
}
QString stateName(int i) {
    return QStringLiteral("S%1").arg(i + 1);
}
QString label(const QMerge::Source &s) {
    return s.name.isEmpty() ? QFileInfo(s.input.path).fileName() : s.name;
}
} // namespace

QMergePage::~QMergePage() {
    m_stop = true;
    m_watcher.waitForFinished();
}
void QMergePage::addPaths(const QStringList &paths) {
    if (paths.isEmpty())
        return;
    if (m_busy) {
        m_pendingPaths.append(paths);
        return;
    }
    QSet<QString> keys;
    for (const auto &s : std::as_const(m_sources))
        keys.insert(QMerge::sourceKey(s.input.path));
    const auto previous = m_sources.size();
    int duplicates = 0;
    for (const auto &path : paths) {
        if (path.isEmpty())
            continue;
        const auto key = QMerge::sourceKey(path);
        if (keys.contains(key)) {
            ++duplicates;
            continue;
        }
        keys.insert(key);
        QMerge::Source src;
        src.input.path = QMerge::resolvePath(path);
        m_directory = QFileInfo(src.input.path).absolutePath();
        m_sources.append(std::move(src));
    }
    if (duplicates)
        m_notice = tr("跳过 %1 份重复结果。").arg(duplicates);
    if (m_sources.size() == previous) {
        status(m_notice, true);
        m_notice.clear();
        return;
    }
    m_sourceIndex = int(previous);
    updateSources();
    emit edited();
    calculate();
}
QMerge::Settings QMergePage::settings() const {
    QMerge::Settings s;
    s.signal = QMerge::Signal(m_signal->currentIndex());
    s.pointwise = m_assignment->currentIndex() != 0;
    s.equalSettings = m_average->currentIndex() == 0;
    s.perScan = m_perScan->isChecked();
    s.autoRange = m_auto->isChecked();
    s.shiftEdges = m_shiftEdges->isChecked();
    s.lower = m_lo->value();
    s.upper = m_hi->value();
    s.width = m_width->value();
    s.energyStep = m_energyStep->value();
    s.maxGap = m_fill->isChecked() ? m_gap->value() : 0;
    return s;
}
QJsonObject QMergePage::state() const {
    auto state = QMerge::parameters(m_sources, settings());
    state["selected_q"] = m_focusQ;
    state["setting"] = m_sourceIndex;
    state["show_settings"] = m_showStates->isChecked();
    state["tab"] = m_tabs->currentIndex();
    state["map_mode"] = m_mapMode->currentIndex();
    state["result_directory"] = m_exported;
    return state;
}
void QMergePage::restore(const QJsonObject &state) {
    if (state.isEmpty() || m_busy)
        return;
    m_restoring = true;
    m_sources.clear();
    for (const auto &v : state["sources"].toArray()) {
        const auto obj = v.toObject();
        QMerge::Source s;
        s.input.path = obj["path"].toString();
        if (s.input.path.isEmpty())
            continue;
        s.input.geometryPath = obj["geometry_table"].toString();
        s.input.enabled = obj["enabled"].toBool(true);
        s.input.scale = obj["scale"].toDouble(1.);
        for (auto item : obj["excluded_crystals"].toArray())
            s.input.excluded.insert(item.toString());
        m_sources.append(std::move(s));
    }
    m_sourceIndex = std::clamp(state["setting"].toInt(), 0, std::max(0, int(m_sources.size()) - 1));
    if (!m_sources.isEmpty())
        m_directory = QFileInfo(m_sources.at(m_sourceIndex).input.path).absolutePath();
    m_focusQ = state["selected_q"].toDouble(NAN);
    m_showStates->setChecked(state["show_settings"].toBool(true));
    m_tabs->setCurrentIndex(std::clamp(state["tab"].toInt(), 0, m_tabs->count() - 1));
    m_mapMode->setCurrentIndex(state["map_mode"].toInt() == 1 ? 1 : 0);
    m_exported = state["result_directory"].toString();
    const auto signal = state["signal"].toString();
    m_signal->setCurrentIndex(signal == "corrected" ? 2 : signal == "input" ? 1 : 0);
    m_assignment->setCurrentIndex(state["pointwise_q"].toBool() ? 1 : 0);
    m_average->setCurrentIndex(state["equal_settings"].toBool(true) ? 0 : 1);
    m_perScan->setChecked(state["divide_by_scan_count"].toBool());
    m_auto->setChecked(state["auto_range"].toBool(true));
    m_shiftEdges->setChecked(state["shift_edges"].toBool());
    m_lo->setValue(state["q_min"].toDouble());
    m_hi->setValue(state["q_max"].toDouble(10.));
    m_width->setValue(state["q_width"].toDouble(.25));
    m_energyStep->setValue(state["energy_step_ev"].toDouble());
    m_fill->setChecked(state["max_empty_bins"].toInt() > 0);
    m_gap->setValue(std::max(1, state["max_empty_bins"].toInt()));
    m_restoring = false;
    updateSources();
    calculate();
}
void QMergePage::schedule() {
    if (m_restoring || m_busy)
        return;
    m_result.reset();
    m_compare->setEnabled(false);
    m_export->setEnabled(false);
    updateControls();
    emit edited();
    m_debounce.start();
}
void QMergePage::calculate() {
    if (m_busy)
        return;
    m_debounce.stop();
    m_result.reset();
    if (m_sources.isEmpty()) {
        updateResult();
        return;
    }
    setBusy(true);
    status(tr("正在读取逐晶体谱并计算 q 分布…"));
    m_watcher.setFuture(
        QtConcurrent::run([sources = m_sources, options = settings(), stop = &m_stop]() mutable {
            Job job;
            job.sources = std::move(sources);
            try {
                qint64 values = 0;
                for (auto &s : job.sources) {
                    ImageUtil::cancel(*stop);
                    if (s.energy.isEmpty()) {
                        const auto input = s.input;
                        try {
                            s = QMerge::read(input);
                        } catch (const std::exception &e) {
                            s = {};
                            s.input = input;
                            s.name = QFileInfo(input.path).fileName();
                            s.error = QString::fromUtf8(e.what());
                        }
                    }
                    values += s.energy.size() * s.crystals.size() * (1 + int(s.hasCorrected));
                    if (values > 60000000)
                        ImageUtil::fail(tr("总谱点数过多。请移除部分文件，或先裁剪到目标能区。"));
                }
                job.result = std::make_shared<QMerge::Result>(QMerge::merge(job.sources, options, *stop));
            } catch (const std::exception &e) {
                job.error = QString::fromUtf8(e.what());
            }
            return job;
        }));
}
void QMergePage::exportResult(const QString &directory) {
    if (!m_result || isBusy() || directory.isEmpty())
        return;
    setBusy(true);
    status(tr("正在导出 q 合并结果…"));
    m_watcher.setFuture(QtConcurrent::run([directory, sources = m_sources, r = m_result, stop = &m_stop] {
        Job job;
        job.directory = directory;
        try {
            QMerge::save(directory, sources, *r, *stop);
        } catch (const std::exception &e) {
            job.error = QString::fromUtf8(e.what());
        }
        return job;
    }));
}
void QMergePage::finish() {
    auto job = m_watcher.result();
    setBusy(false);
    if (!job.directory.isEmpty()) {
        if (!job.error.isEmpty())
            showError(job.error);
        else {
            m_exported = job.directory;
            status(tr("已导出至 %1").arg(QDir::toNativeSeparators(m_exported)));
            updateControls();
            emit exported(m_exported);
            emit edited();
        }
    } else {
        m_sources = std::move(job.sources);
        m_result = std::move(job.result);
        updateSources();
        updateResult();
        if (!job.error.isEmpty()) {
            if (m_stop)
                status(tr("已取消。可点「重新载入」再次计算。"), true);
            else
                showError(job.error);
        }
        m_notice.clear();
    }
    if (!m_pendingPaths.isEmpty())
        addPaths(std::exchange(m_pendingPaths, QStringList{}));
}
void QMergePage::updateControls() {
    m_lo->setEnabled(!m_auto->isChecked());
    m_hi->setEnabled(!m_auto->isChecked());
    m_shiftEdges->setEnabled(m_auto->isChecked() && m_assignment->currentIndex() == 0);
    m_gap->setEnabled(m_fill->isChecked());
    m_remove->setEnabled(hasSources());
    m_geometry->setEnabled(hasSources());
    m_reload->setEnabled(hasSources());
    m_export->setEnabled(bool(m_result));
    m_openFolder->setVisible(!m_busy && !m_exported.isEmpty());
    m_openFolder->setToolTip(QDir::toNativeSeparators(m_exported));
}
void QMergePage::setBusy(bool active) {
    m_busy = active;
    if (active)
        m_stop = false;
    m_actions->setEnabled(!active);
    m_controls->setEnabled(!active);
    m_view->setEnabled(!active);
    m_progress->setVisible(active);
    m_cancel->setVisible(active);
    m_cancel->setEnabled(active);
    updateControls();
}
void QMergePage::status(const QString &message, bool warning) {
    m_status->setToolTip(message);
    UiTheme::setStatus(m_status, message, warning ? UiTheme::Tone::Warning : UiTheme::Tone::Neutral);
}
void QMergePage::showError(const QString &message) {
    m_status->setToolTip(message);
    UiTheme::setStatus(m_status, message, UiTheme::Tone::Error);
}
void QMergePage::updateSources() {
    const QSignalBlocker block(m_files);
    m_files->setRowCount(0);
    m_files->setRowCount(int(m_sources.size()));
    for (int i = 0; i < m_sources.size(); ++i) {
        const auto &s = m_sources.at(i);
        const auto prefix = stateName(i);
        auto title = label(s);
        // Standard XRI exports end with a timestamp and a long random id.
        // Keep the informative part visible. The full path is in the tooltip.
        static const QRegularExpression stamp(
            "_(?:raw|near_edge|spectrum)_([0-9]{8})_([0-9]{6})_[0-9]+_[0-9a-f]+$");
        const auto match = stamp.match(title);
        if (match.hasMatch())
            title = title.left(match.capturedStart()) + " · " + match.captured(2).left(2) + ":" +
                    match.captured(2).mid(2, 2);
        const auto id = prefix + "  " + title;
        QStringList lines{prefix + "  " + QDir::toNativeSeparators(s.input.path)};
        if (!s.geometryFile.isEmpty())
            lines.append(QDir::toNativeSeparators(s.geometryFile));
        QStringList angles;
        for (auto it = s.angles.constBegin(); it != s.angles.constEnd(); ++it)
            if (it.value().isDouble())
                angles.append(it.key() + " " + number(it.value().toDouble(), 2) + "°");
        if (!angles.isEmpty())
            lines.append(angles.join("   "));
        if (!s.error.isEmpty())
            lines.append(s.error);
        const auto tooltip = lines.join("\n");
        auto *item = cell(m_files, i, 0, id, tooltip);
        check(item, s.input.enabled);
        item->setForeground(s.error.isEmpty() ? QMergeView::settingColor(i) : QColor("#a22f35"));
        const auto n = std::count_if(s.crystals.cbegin(), s.crystals.cend(), [&](const auto &c) {
            return c.issue.isEmpty() && !s.input.excluded.contains(c.label);
        });
        cell(m_files, i, 1, s.error.isEmpty() ? QString::number(n) : "!", tooltip);
        auto *scale = new QDoubleSpinBox;
        scale->setObjectName("QMergeScale" + QString::number(i));
        scale->setDecimals(6);
        scale->setRange(.000001, 1.e6);
        scale->setSingleStep(.05);
        scale->setButtonSymbols(QAbstractSpinBox::NoButtons);
        scale->setKeyboardTracking(false);
        scale->setValue(s.input.scale);
        scale->setToolTip(tr("%1 的强度倍率").arg(prefix));
        m_files->setCellWidget(i, 2, scale);
        connect(scale, &QDoubleSpinBox::valueChanged, this, [this, i](double value) {
            m_sources[i].input.scale = value;
            schedule();
        });
    }
    if (hasSources())
        m_files->setCurrentCell(m_sourceIndex, 0);
    updateSourceInfo();
    updateCrystals();
    updateControls();
}
void QMergePage::updateSourceInfo() {
    m_autoGeometry->setVisible(hasSources() && !m_sources.at(m_sourceIndex).input.geometryPath.isEmpty());
    if (m_sources.isEmpty()) {
        m_sourceInfo->setText(tr("按角度添加谱。勾选参与合并的状态。"));
        m_sourceInfo->setToolTip({});
        return;
    }
    const auto &s = m_sources.at(m_sourceIndex);
    QStringList info;
    if (!s.sample.isEmpty())
        info.append(s.sample);
    if (!s.measurement.isEmpty())
        info.append(s.measurement);
    else if (!s.edge.isEmpty())
        info.append(s.edge);
    QStringList changed;
    for (auto it = s.angles.constBegin(); it != s.angles.constEnd(); ++it) {
        if (!it.value().isDouble())
            continue;
        if (std::any_of(m_sources.cbegin(), m_sources.cend(), [&](const auto &other) {
                const auto angle = other.angles.value(it.key());
                return angle.isDouble() && std::abs(angle.toDouble() - it.value().toDouble()) > .0001;
            }))
            changed.append(it.key() + " " + number(it.value().toDouble(), 2) + "°");
    }
    if (!s.energy.isEmpty()) {
        info.append(tr("%1–%2 eV").arg(number(s.energy.first(), 2), number(s.energy.last(), 2)));
        info.append(s.summedScans ? tr("累加 %1 扫").arg(s.summedScans) : tr("累加数未知"));
        info.append(s.unit.isEmpty() ? tr("单位未知") : s.unit);
    }
    auto description = info.join(" · ");
    if (!changed.isEmpty())
        description += "\n" + changed.join("   ");
    m_sourceInfo->setText(s.error.isEmpty() ? description : s.error);
    if (auto *item = m_files->item(m_sourceIndex, 0))
        m_sourceInfo->setToolTip(item->toolTip());
}

void QMergePage::updateCrystals() {
    const QSignalBlocker block(m_crystals);
    const int previous = m_crystals->currentRow();
    const int scroll = m_crystals->verticalScrollBar()->value();
    int n = 0;
    for (const auto &s : std::as_const(m_sources))
        n += int(s.crystals.size());
    m_crystals->setRowCount(n);
    int row = 0;
    for (int i = 0; i < m_sources.size(); ++i) {
        const auto &s = m_sources.at(i);
        for (const auto &c : s.crystals) {
            auto *item = cell(m_crystals, row, 0, stateName(i), label(s));
            item->setData(Qt::UserRole, i);
            item->setForeground(QMergeView::settingColor(i));
            if (c.issue.isEmpty())
                check(item, !s.input.excluded.contains(c.label));
            cell(m_crystals, row, 1, c.label);
            cell(m_crystals, row, 2, number(c.q));
            cell(m_crystals, row, 3, number(c.dq));
            cell(m_crystals, row, 4, number(c.angleDeg, 3));
            cell(m_crystals, row, 5, number(c.analyzerKev, 6));
            cell(m_crystals, row, 6, s.input.enabled ? c.issue : tr("状态未启用"));
            ++row;
        }
    }
    if (previous >= 0 && previous < n)
        m_crystals->setCurrentCell(previous, 0, QItemSelectionModel::NoUpdate);
    m_crystals->verticalScrollBar()->setValue(scroll);
}

void QMergePage::toggleCrystals(bool enabled) {
    if (m_busy)
        return;
    for (const auto &index : m_crystals->selectionModel()->selectedRows()) {
        auto *item = m_crystals->item(index.row(), 0);
        if (item->flags().testFlag(Qt::ItemIsUserCheckable))
            item->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
    }
}
void QMergePage::updateGaps() {
    const QSignalBlocker block(m_gaps);
    m_gaps->setRowCount(0);
    m_gapNote->clear();
    if (!m_result)
        return;
    const auto &r = *m_result;
    if (r.gaps.isEmpty()) {
        m_gapNote->setText(tr("当前分箱的每个能损点都有实测值。"));
        return;
    }
    m_gapNote->setText(
        tr("共 %1 段。按相邻同类分箱归组，估算点仍计入无实测点。双击可定位到该段首箱。").arg(r.gaps.size()));
    m_gaps->setRowCount(int(r.gaps.size()));
    for (int k = 0; k < r.gaps.size(); ++k) {
        const auto &gap = r.gaps.at(k);
        const auto text = gap.kind == QMerge::Gap::Uncovered ? tr("无晶体覆盖")
                          : gap.kind == QMerge::Gap::Invalid ? tr("无有效强度")
                                                             : tr("能区不全");
        cell(m_gaps, k, 0, text);
        cell(m_gaps, k, 1, number(r.bins[gap.firstBin].low, 6));
        cell(m_gaps, k, 2, number(r.bins[gap.lastBin].high, 6));
        cell(m_gaps, k, 3, QString::number(gap.lastBin - gap.firstBin + 1));
        cell(m_gaps, k, 4, QString::number(gap.missing));
        cell(m_gaps, k, 5, QString::number(gap.missing - gap.invalid));
        cell(m_gaps, k, 6, QString::number(gap.invalid));
        cell(m_gaps, k, 7, QString::number(gap.estimated));
        cell(m_gaps, k, 8, QString::number(gap.missing - gap.estimated));
    }
}
void QMergePage::updateResult() {
    m_view->setCurrentIndex(int(hasSources()));
    m_coverage->setResult(m_result);
    m_map->setResult(m_result);
    m_coverage->setVisible(bool(m_result));
    m_compare->setEnabled(false);
    m_tabs->setTabEnabled(1, bool(m_result));
    m_tabs->setTabEnabled(3, bool(m_result));
    updateGaps();
    updateControls();
    if (!m_result) {
        m_bins->setRowCount(0);
        updatePlot();
        m_summary->setText(tr("请检查输入文件和分箱设置"));
        if (!hasSources()) {
            m_focusQ = NAN;
            status(tr("可拖入多个谱文件或结果目录  ·  Ctrl+I 添加谱文件  ·  F1 查看说明"));
        }
        return;
    }
    const auto &r = *m_result;
    if (r.options.autoRange) {
        const QSignalBlocker lo(m_lo), hi(m_hi);
        m_lo->setValue(r.options.lower);
        m_hi->setValue(r.options.upper);
    }
    const int count = int(r.bins.size());
    const auto across =
        std::count_if(r.bins.begin(), r.bins.end(), [](const auto &b) { return b.crossSetting > 0; });
    m_summary->setText(
        tr("%1 条晶体谱  ·  %2 箱有实测  ·  %3 箱重叠（跨状态 %6）  ·  %4 箱无实测  ·  %5 箱含估算")
            .arg(r.usedCrystals)
            .arg(count - r.missing)
            .arg(r.overlapping)
            .arg(r.missing)
            .arg(r.estimated)
            .arg(across));
    m_summary->setToolTip(tr("柱高为该箱贡献过数据的晶体谱条数，颜色对应左侧状态。下方色带按逐点覆盖标识。"));
    int focus = r.indexOf(m_focusQ);
    {
        const QSignalBlocker block(m_bins);
        m_bins->setRowCount(0);
        m_bins->setRowCount(count);
        int firstMeasured = -1, firstOverlap = -1;
        for (int k = 0; k < count; ++k) {
            const auto &b = r.bins.at(k);
            if (b.measured && firstMeasured < 0)
                firstMeasured = k;
            if (b.crossSetting && firstOverlap < 0)
                firstOverlap = k;
            QStringList members;
            for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it) {
                QStringList names;
                for (int j : it->members)
                    names.append(m_sources.at(it.key()).crystals.at(j).label);
                names.sort();
                members.append(stateName(it.key()) + "  " + names.join(", "));
            }
            const auto tooltip = tr("q %1–%2 Å⁻¹\n实测 %3 / %4 点 · 跨状态重叠 %5 点 · 估算 %6 点")
                                     .arg(b.low)
                                     .arg(b.high)
                                     .arg(b.measured)
                                     .arg(r.energy.size())
                                     .arg(b.crossSetting)
                                     .arg(b.estimated) +
                                 "\n" + members.join("\n");
            cell(m_bins, k, 0, number(b.center()), tooltip);
            cell(m_bins, k, 1, number(b.meanQ), tooltip);
            cell(m_bins, k, 2, QString::number(b.crystals), tooltip);
            cell(m_bins, k, 3, QString::number(b.parts.size()), tooltip);
            auto type = b.crossSetting ? tr("跨状态")
                        : b.overlaps   ? tr("重叠")
                        : b.measured   ? tr("实测")
                        : b.estimated  ? tr("估算")
                                       : tr("缺测");
            if (b.measured && b.measured < r.energy.size())
                type += "*";
            auto *flag = cell(m_bins, k, 4, type, tooltip);
            flag->setForeground(b.measured || b.estimated ? QMergeView::binColor(b).darker(125)
                                                          : QColor("#68798a"));
        }
        if (focus < 0)
            focus = firstOverlap >= 0 ? firstOverlap : firstMeasured;
    }
    selectBin(focus);
    const auto channel = r.options.signal == QMerge::Signal::Corrected ? tr("扣背景强度") : tr("输入强度");
    const auto grid = tr("%1  ·  能损 %2–%3 eV，共 %4 点")
                          .arg(channel, number(r.energy.first(), 3), number(r.energy.last(), 3))
                          .arg(r.energy.size());
    auto notices = r.warnings;
    if (r.outside)
        notices.append(tr("%1 条晶体谱在范围外。").arg(r.outside));
    if (!m_notice.isEmpty())
        notices.prepend(m_notice);
    status(grid +
               (notices.isEmpty() ? tr("  ·  点击柱形或表格可查看对应谱线。") : "  ·  " + notices.join(" ")),
           !notices.isEmpty());
}
void QMergePage::selectBin(int index) {
    if (!m_result || index < 0 || index >= m_bins->rowCount())
        return;
    {
        const QSignalBlocker block(m_bins);
        m_bins->setCurrentCell(index, 0);
        m_bins->scrollToItem(m_bins->item(index, 0));
    }
    updatePlot();
}
void QMergePage::updatePlot() {
    const int k = m_bins->currentRow();
    const bool valid = m_result && k >= 0 && k < m_result->bins.size();
    m_compare->setEnabled(false);
    m_compare->setToolTip(tr("仅完整实测谱可加入比较，含缺点的谱请导出查看。"));
    m_plot->setVisible(false);
    m_showStates->setVisible(false);
    m_noSpectrum->setVisible(true);
    if (!valid) {
        m_noSpectrum->setText(tr("没有可显示的分箱谱。请检查下方提示或切到「逐晶体」核对选择。"));
        m_detail->clear();
        m_plot->setCurves({}, {});
        return;
    }
    m_coverage->selectBin(k);
    m_map->selectBin(k);
    const auto &r = *m_result;
    const auto &b = r.bins[k];
    m_focusQ = b.center();
    const auto range =
        QString("q [%1, %2%3 Å⁻¹").arg(b.low).arg(b.high).arg(k + 1 == r.bins.size() ? "]" : ")");
    m_detail->setText(range + "  ·  " +
                      tr("实测 %1/%2 点 · 估算 %3 点").arg(b.measured).arg(r.energy.size()).arg(b.estimated));
    m_detail->setToolTip(m_bins->item(k, 0)->toolTip());
    if (!b.measured && !b.estimated) {
        m_plot->setCurves({}, {});
        m_noSpectrum->setText(tr("此箱没有有效测量。\n可调整箱宽或补测该 q 区间。"));
        return;
    }
    m_noSpectrum->setVisible(false);
    m_plot->setVisible(true);
    m_showStates->setVisible(b.parts.size() > 1);
    QVector<SpectrumCurve> curves;
    if (m_showStates->isChecked() && b.parts.size() > 1) {
        for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it)
            curves.append({stateName(it.key()), r.energy, it->profile, QMergeView::settingColor(it.key()),
                           false, SpectrumCurve::Draw::Line});
    }
    QVector<double> measured, estimated;
    for (const auto &v : b.cells) {
        measured.append(v.measured);
        estimated.append(v.estimate);
    }
    if (b.measured)
        curves.append({tr("合并谱"), r.energy, measured, QColor("#192f50"), false,
                       SpectrumCurve::Draw::Samples, SpectrumCurve::Role::Total});
    if (b.estimated)
        curves.append({tr("估算谱"), r.energy, estimated, QColor("#c06b0d"), true});
    m_plot->setCurves(curves,
                      b.measured ? tr("有效 q 均值 %1 Å⁻¹").arg(number(b.meanQ))
                                 : tr("仅插值 · 箱心 q %1 Å⁻¹").arg(number(b.center())),
                      "Energy transfer (eV)", r.unit);
    m_compare->setEnabled(b.measured == r.energy.size());
    m_compare->setToolTip(m_compare->isEnabled() ? tr("将当前实测合并谱加入数据比较。")
                                                 : tr("仅完整实测谱可加入比较，含缺点的谱请导出查看。"));
}
void QMergePage::compare() {
    const int k = m_bins->currentRow();
    if (!m_result || isBusy() || k < 0 || k >= m_result->bins.size())
        return;
    const auto &b = m_result->bins[k];
    if (b.measured != m_result->energy.size())
        return;
    QVector<double> y;
    for (const auto &v : b.cells)
        y.append(v.measured);
    const auto name = tr("合并谱 · q %1 Å⁻¹").arg(number(b.meanQ));
    const auto description = tr("多角度 q 合并 · 箱 %1–%2 Å⁻¹ · %3 条晶体谱 · %4")
                                 .arg(b.low)
                                 .arg(b.high)
                                 .arg(b.crystals)
                                 .arg(m_result->options.equalSettings ? tr("各状态等权") : tr("各晶体等权"));
    emit compareRequested(name, m_result->energy, y, description, b.meanQ);
}
