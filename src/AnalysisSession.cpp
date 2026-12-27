#include "BondFigures.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingIO.h"
#include "ProjectArchive.h"
#include "Save.h"
#include <QtWidgets>
#include <algorithm>
#include <utility>

namespace {
// Only explicit user choices belong to the project. Avoid storing transient
// widget properties (translated labels, disabled states and progress text).
class Controls {
    QJsonObject &data;
    bool restoring;

  public:
    Controls(QJsonObject &value, bool restore) : data(value), restoring(restore) {}

    template <class Widget> void operator()(const QString &name, Widget *widget) {
        if (!widget)
            return;
        const auto key = [&] {
            if constexpr (std::is_same_v<Widget, QComboBox> || std::is_same_v<Widget, QTabWidget>)
                return "currentIndex";
            else if constexpr (std::is_same_v<Widget, QLineEdit>)
                return "text";
            else if constexpr (std::is_same_v<Widget, QCheckBox>)
                return "checked";
            else
                return "value";
        }();
        if (!restoring) {
            data.insert(name, QJsonValue::fromVariant(widget->property(key)));
            return;
        }
        if (!data.contains(name))
            return;
        const auto value = data.value(name);
        if constexpr (std::is_same_v<Widget, QComboBox> || std::is_same_v<Widget, QTabWidget>) {
            const auto index = value.toInt(-1);
            if (index < 0 || index >= widget->count())
                return;
        }
        const QSignalBlocker block(widget);
        widget->setProperty(key, value.toVariant());
    }
};
} // namespace

QJsonObject ImagingDialog::projectState() const {
    auto state = sampleState();
    if (!m_haveResult && !m_offlineView.isEmpty()) {
        state["project_view"] = m_offlineView;
        return state;
    }
    QJsonObject view{{"step", m_tabs->currentIndex()},
                     {"show_result", m_haveResult},
                     {"method", m_method->currentData().toInt()},
                     {"plane", m_plane->currentIndex()},
                     {"display", m_display->currentIndex()},
                     {"slice", m_slice->value()},
                     {"psf", m_psfChoice->currentText()},
                     {"model_source", m_modelSource->currentData().toInt()},
                     {"model_level", m_modelLevel->text()},
                     {"show_low", m_showLow->isChecked()},
                     {"low_percent", m_lowPercent->value()},
                     {"depth_index", m_depthIndex},
                     {"roi_row", m_rois->currentRow()},
                     {"rotation_period", m_rotationPeriod->value()},
                     {"validation_active", m_excludeButton->isEnabled()},
                     {"run_log", m_log->toPlainText()}};
    view["signed_log"] = findChild<QCheckBox *>("ImagingLogScale")->isChecked();
    view["log_section"] = findChild<QListWidget *>("ImagingLogSections")->currentRow();
    ProjectArchive results;
    if (m_haveResult) {
        view["model"] = m_model->projectView();
        results.surfaces = m_model->surfaces();
        view["depth_report"] = m_depthReport;
        view["boundary_report"] = m_boundaryReport;
        view["psf_comparison"] = m_psfComparison;
    }
    if (!m_validation.report.isEmpty())
        results.imaging = m_validation;
    view["analysis"] = results.encode();
    state["project_view"] = view;
    return state;
}

void ImagingDialog::restoreProjectState(const QJsonObject &state) {
    auto config = state;
    const auto view = config.take("project_view").toObject();
    auto results = ProjectArchive::decode(view["analysis"].toObject());
    applyConfiguration(config);
    if (view.isEmpty())
        return;
    if (results.imaging) {
        m_validation = std::move(*results.imaging);
        refreshValidation();
        m_excludeButton->setEnabled(view["validation_active"].toBool());
        m_includeButton->setEnabled(view["validation_active"].toBool());
        const auto row = view["roi_row"].toInt(-1);
        if (row >= 0 && row < m_rois->rowCount())
            m_rois->setCurrentCell(row, 0);
    }
    const auto directory = m_lastSavedResults.value("reconstruction").toString();
    if (view["show_result"].toBool() && !directory.isEmpty()) {
        if (!QFileInfo(directory).isDir() || !loadResult(directory, true)) {
            m_offlineView = view;
            status(tr("成像结果不可用，已保留参数和结果路径：%1").arg(directory), true);
        } else {
            const auto choose = [](QComboBox *box, int index) {
                if (index >= 0 && index < box->count())
                    box->setCurrentIndex(index);
            };
            choose(m_method, m_method->findData(view["method"].toInt()));
            choose(m_plane, view["plane"].toInt());
            choose(m_display, view["display"].toInt());
            m_slice->setValue(view["slice"].toInt());
            choose(m_psfChoice, m_psfChoice->findText(view["psf"].toString()));
            choose(m_modelSource, m_modelSource->findData(view["model_source"].toInt()));
            m_modelLevel->setText(view["model_level"].toString());
            m_showLow->setChecked(view["show_low"].toBool());
            m_lowPercent->setValue(view["low_percent"].toDouble());
            m_depthIndex = std::clamp(view["depth_index"].toInt(-1), -1, int(m_result.axes.at(0).size()) - 1);
            m_rotationPeriod->setValue(view["rotation_period"].toDouble(6.));
            m_depthReport = view["depth_report"].toObject();
            m_boundaryReport = view["boundary_report"].toObject();
            m_psfComparison = view["psf_comparison"].toObject();
            refreshImage();
            refreshTrajectory();
            refreshDepth();
            m_model->restoreProjectView(view["model"].toObject(), m_result.axes, results.surfaces);
        }
    }
    m_log->setPlainText(view["run_log"].toString());
    findChild<QCheckBox *>("ImagingLogScale")->setChecked(view["signed_log"].toBool());
    auto *choices = findChild<QListWidget *>("ImagingLogSections");
    choices->setCurrentRow(std::clamp(view["log_section"].toInt(), 0, choices->count() - 1));
    selectStep(view["step"].toInt());
    refreshActions();
}

void BondWorkspace::projectControls(QJsonObject &view, bool restore) const {
    Controls field(view, restore);
    field("calibration_plot", m_calibrationPlots);
    field("monitor_normalized", m_monitorNormalized);
    field("spectral_plot", m_plots);
    field("figure", m_figures);
    field("contrast_mode", m_mode);
    field("spectral_style", m_spectralStyle);
    field("background_mode", m_backgroundMode);
    field("background", m_background);
    field("normalization", m_normalization);
    field("wide_file", m_wideSpectrum);
    field("hf_table", m_hfTable);
    field("composition", m_composition);
    field("high_q", m_highQ);
    field("core_scale", m_coreScale);
    field("valence_cutoff", m_valenceCutoff);
    for (int i = 0; i < int(m_comptonWindows.size()); ++i)
        field(QStringLiteral("compton_%1").arg(i), m_comptonWindows[i]);
    field("x", m_x);
    field("y", m_y);
    field("z", m_z);
    field("channel", m_channel);
    field("single_energy", m_point);
    field("energy_a", m_ea);
    field("energy_b", m_eb);
    field("integral_low", m_integralLo);
    field("integral_high", m_integralHi);
    field("level", m_level);
    field("level_2", m_level2);
    field("second_surface", m_secondSurface);
    field("from_z", m_firstZ);
    field("count_z", m_countZ);
    field("stride_z", m_strideZ);
    field("channel_off", m_offChannel);
    field("channel_on", m_onChannel);
    field("concentration_floor", m_concentrationFloor);
    field("carbon_fwhm", m_carbonFwhm);
    field("carbon_rate", m_carbonRate);
    field("carbon_sigma", m_carbonSigma);
    field("carbon_support", m_carbonSupport);
    field("dip_level", m_dipLevel);
    field("pi_level", m_piLevel);
    field("show_pi", m_showPi);
    field("waterfall_from", m_waterfallFrom);
    field("waterfall_to", m_waterfallTo);
    field("diamond_fill", m_diamondFill);
    field("matrix_reference_file", m_referenceFiles[0]);
    field("target_reference_file", m_referenceFiles[1]);
    field("reference_window", m_referenceWindow);
    field("reference_analyzer", m_referenceAnalyzer);
    field("reference_threshold", m_referenceThreshold);
    field("reference_z", m_referenceZ);
}

QJsonObject BondWorkspace::projectState() const {
    auto state = sampleState();
    QJsonObject view{{"step", m_tabs->currentIndex()},
                     {"show_volume", hasVolume()},
                     {"spatial_row", m_spatialTable->currentRow()},
                     {"crystal", m_crystalChoice->currentData().toString()},
                     {"loss", m_loss->isChecked()},
                     {"analyzer", m_analyzer->value()},
                     {"processed", m_dataSource->currentIndex() > 0},
                     {"method", m_dataSource->itemText(1)},
                     {"normalized", m_normalized},
                     {"subtracted", m_subtracted}};
    if (m_direct && m_activeCrystal >= 0 && m_activeCrystal < m_direct->crystals.size())
        view["base_crystal"] = m_direct->crystals.at(m_activeCrystal).key;
    if (!hasVolume() && !m_projectView.isEmpty()) {
        state["project_view"] = m_projectView;
        return state;
    }
    projectControls(view, false);
    ProjectArchive results;
    if (m_spatial) {
        results.spatial = *m_spatial;
        QJsonArray included;
        for (const auto &geometry : selectedGeometry())
            included.append(geometry.key);
        view["selected_geometry"] = included;
    } else if (m_checkedInputs) {
        results.inputs = *m_checkedInputs;
    }
    if (hasVolume()) {
        view["surface"] = m_surface->projectView();
        view["waterfall"] = m_spectralFigure->projectView();
        results.surfaces = m_surface->surfaces();
        results.processed = m_processed;
        if (m_meanProcessing) {
            for (const auto &item : m_meanProcessing->crystals)
                results.crystals.append(item.settings());
            if (m_meanProcessing->mean)
                results.mean = m_meanProcessing->mean->settings();
        }
        results.reference = m_projectReference;
    }
    view["analysis"] = results.encode();
    state["project_view"] = view;
    return state;
}

void BondWorkspace::restoreProjectState(const QJsonObject &state) {
    auto config = state;
    auto view = config.take("project_view").toObject();
    applyConfiguration(config);
    if (view.isEmpty())
        return;
    auto results = ProjectArchive::decode(view["analysis"].toObject());
    if (results.spatial) {
        m_spatial = std::make_shared<DirectSpatial>(std::move(*results.spatial));
        m_checkedInputs = std::make_shared<BondInputs>(m_spatial->inputs);
    } else if (results.inputs) {
        m_checkedInputs = std::make_shared<BondInputs>(std::move(*results.inputs));
    }
    if (m_checkedInputs)
        showValidation(m_checkedInputs->validation);
    if (m_spatial) {
        showGeometry();
        if (view.contains("selected_geometry")) {
            const QSignalBlocker block(m_spatialTable);
            const auto included = view["selected_geometry"].toArray();
            for (int row = 0; row < m_spatial->crystals.size(); ++row) {
                auto *item = m_spatialTable->item(row, crystalChoiceColumn);
                if (item && item->flags().testFlag(Qt::ItemIsUserCheckable))
                    item->setCheckState(included.contains(m_spatial->crystals.at(row).key) ? Qt::Checked
                                                                                           : Qt::Unchecked);
            }
        }
        const auto row = view["spatial_row"].toInt(-1);
        if (row >= 0 && row < m_spatialTable->rowCount())
            m_spatialTable->setCurrentCell(row, 0);
        updateBinEstimate();
    }
    if (view["show_volume"].toBool()) {
        const auto file = m_lastSavedResults.value("volume").toString();
        m_projectView = view;
        if (QFileInfo(file).isFile()) {
            m_openingProjectVolume = true;
            openVolume(file);
            return;
        }
        status(tr("四维结果不可用，已保留标定和结果路径：%1").arg(file));
    }
    projectControls(view, true);
    if (m_spatial)
        showMonitorCalibration();
    selectStage(Stage(std::clamp(view["step"].toInt(), 0, int(Results))));
    syncViewControls();
    refreshWorkflow();
}

void BondWorkspace::restoreVolumeView() {
    auto view = std::exchange(m_projectView, {});
    if (!hasVolume() || view.isEmpty())
        return;
    const auto crystal = m_crystalChoice->findData(view["crystal"].toString());
    if (m_direct) {
        const auto base = m_crystalChoice->findData(view["base_crystal"].toString());
        if (base >= 0 && base < m_direct->crystals.size())
            m_crystalChoice->setCurrentIndex(base);
        if (crystal >= 0)
            m_crystalChoice->setCurrentIndex(crystal);
    } else {
        m_analyzer->setValue(view["analyzer"].toDouble());
    }
    m_loss->setChecked(view["loss"].toBool());
    projectControls(view, true);
    if (m_spatial)
        showMonitorCalibration();
    m_level2->setVisible(m_secondSurface->isChecked());
    auto results = ProjectArchive::decode(view["analysis"].toObject());
    if (!results.processed.isEmpty() && results.processed.size() == m_volume.intensity.size() &&
        !m_spectralMean)
        m_processed = std::move(results.processed);
    if (m_direct && m_spectralMean && results.mean &&
        (results.crystals.isEmpty() || results.crystals.size() == m_spectralMean->crystals().size())) {
        MeanProcessing plan;
        for (auto &item : results.crystals)
            plan.crystals.emplaceBack(m_volume.axes[0], m_direct->channelCovered, std::move(item));
        plan.mean.emplace(m_spectralMean->energyEv(), m_spectralMean->coverage(plan.crystals), *results.mean);
        m_meanProcessing = std::move(plan);
    }
    if (m_meanProcessing || !m_processed.isEmpty()) {
        const QSignalBlocker block(m_dataSource);
        m_normalized = view["normalized"].toBool();
        m_subtracted = view["subtracted"].toBool();
        m_dataSource->addItem(view["method"].toString());
        m_dataSource->setCurrentIndex(view["processed"].toBool() ? 1 : 0);
    }
    if (results.reference) {
        const auto &axes = m_volume.axes;
        const auto &ref = *results.reference;
        if (axes[1].size() > 1 && axes[2].size() > 1 && ref.z >= 0 && ref.z < axes[3].size() &&
            ref.total.size() == axes[1].size() * axes[2].size())
            showReferenceMaps(ref);
    }
    selectStage(Stage(std::clamp(view["step"].toInt(int(Volume)), 0, int(Results))));
    syncViewControls();
    refreshWorkflow();
    refreshVoxel();
    refreshMap();
    // Map evaluation suggests initial contour levels. Reapply the actual
    // levels from the project only after the field has been recomputed.
    Controls field(view, true);
    field("level", m_level);
    field("level_2", m_level2);
    m_spectralFigure->restoreProjectView(view["waterfall"].toObject());
    m_surface->restoreProjectView(view["surface"].toObject(), spatialAxes(), results.surfaces);
}

QString BondWorkspace::saveProjectVolume(const QString &sampleDirectory) const {
    if (!m_volumePendingSave || !m_direct)
        return {};
    const auto directory = QDir(sampleDirectory).filePath("ixs/results");
    if (!QDir().mkpath(directory))
        ImageUtil::fail(tr("无法创建四维结果目录：%1").arg(directory));
    const auto file =
        QDir(directory).filePath("volume_" + QUuid::createUuid().toString(QUuid::Id128) + ".h5");
    const std::atomic_bool stop{false};
    BondImaging::saveV2(file, *m_direct, stop);
    return file;
}

void BondWorkspace::acceptProjectVolume(const QString &file) {
    m_lastSavedResults["volume"] = file;
    m_volumePendingSave = false;
    m_output->setText(file);
    m_volumeFileStatus->setText(tr("结果文件：%1").arg(QDir::toNativeSeparators(file)));
    syncViewControls();
}
