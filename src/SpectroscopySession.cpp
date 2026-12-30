#include "SpectroscopySession.h"
#include "ImagingIO.h"
#include "Save.h"
#include "SpectroscopyDialog.h"
#include "SpectrumProcessingPage.h"
#include <QtWidgets>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace {
QString tr(const char *text) {
    return QCoreApplication::translate("SpectroscopySession", text);
}

void require(bool valid) {
    if (!valid)
        ImageUtil::fail(tr("谱学结果快照中的数据尺寸或通道无效。"));
}
} // namespace

void SpectroscopySession::validate() const {
    const auto &c = calibration;
    const auto validSeries = [](const QVector<double> &v, qsizetype n) { require(v.isEmpty() || v.size() == n); };
    const auto checkScan = [&](const SpectrumScan &scan, bool images) {
        const auto n = scan.energyKev.size();
        require(n >= 2 && scan.i0After.size() == n && scan.i0Before.size() == n &&
                scan.raw.size() == 75 && scan.filtered.size() == 75 && (!images || scan.images.size() == 2) &&
                (scan.air.isEmpty() || scan.air.size() == 75));
        for (const int index : scan.glitches)
            require(index >= 0 && index < n);
        for (int i = 0; i < 75; ++i) {
            validSeries(scan.raw[i], n);
            validSeries(scan.filtered[i], n);
            if (c.adjusted.items().at(i).state == RoiState::Valid)
                require(scan.raw[i].size() == n && scan.filtered[i].size() == n);
            if (!scan.air.isEmpty())
                validSeries(scan.air[i].background, n);
        }
    };
    if (!c.images.isEmpty() || calibrated) {
        require(c.images.size() == 2 && c.maskImages.size() == 2 && c.sizes.size() == 2 &&
                c.pixels.size() == 75 && c.filteredPixels.size() == 75 && c.fits.size() == 75);
        for (int i = 0; i < 2; ++i) {
            const auto size = c.sizes[i];
            require(size == QSize(c.images[i].width, c.images[i].height) &&
                    size == QSize(c.maskImages[i].width, c.maskImages[i].height));
        }
        for (int i = 0; i < 75; ++i) {
            const int detector = c.adjusted.items()[i].detector == "D_MINIPIX" ? 1 : 0;
            for (const auto *pixels : {&c.pixels[i], &c.filteredPixels[i]})
                for (const int p : *pixels)
                    require(p >= 0 && p < c.images[detector].values.size());
        }
    }
    if (calibrated) {
        checkScan(c.scan, false);
        for (const auto &fit : c.fits)
            validSeries(fit.fitted, c.scan.energyKev.size());
    }
    require(scans.isEmpty() || calibrated);
    for (const auto &scan : scans)
        checkScan(scan, true);
    const auto n = result.energyTransferEv.size();
    if (n) {
        require(n > 1 && !scans.isEmpty() && result.total.size() == n && result.crystals.size() == 75 &&
                result.momentum.size() == 75 && result.analyzerEnergyKev.size() == 75 &&
                result.scatteringAngleDeg.size() == 75 && result.reasons.size() == 75 &&
                result.included.size() == 75 && result.included.contains(true) &&
                (result.airBackground.isEmpty() || result.airBackground.size() == 75));
        for (int r = 0; r < 75; ++r)
            if (result.included[r])
                require(result.crystals.at(r).size() == n);
        for (const auto &values : result.modules)
            require(values.size() == n);
        validSeries(result.airTotal, n);
        for (const auto &values : result.airBackground)
            validSeries(values, n);
    }
    for (const auto *spectrum : {&wide, &stitched, &analysisInput, &referenceWide}) {
        for (auto it = spectrum->crystals.cbegin(); it != spectrum->crystals.cend(); ++it) {
            const auto &axis = spectrum->energyForCrystal(it.key());
            require(!axis.isEmpty() && axis.size() == it->size());
            if (spectrum == &analysisInput)
                require(axis.size() == spectrum->energyEv.size());
        }
        for (const auto &indices : spectrum->pointSources)
            require(indices.size() == spectrum->energyEv.size());
    }
    if (reference) {
        const auto count = reference->pz.size();
        require(count > 0 && reference->corrected.size() == count && reference->measured.size() == count &&
                reference->symmetric.size() == count && reference->odd.size() == count);
    }
    for (const auto *fits : {&analysis.spectra, &previews}) {
        const auto count = fits == &previews || subtracted ? analysisInput.energyEv.size() : n;
        for (const auto &fit : *fits) {
            require(count && fit.total.corrected.size() == count && fit.total.background.size() == count);
            for (auto it = fit.terms.cbegin(); it != fit.terms.cend(); ++it) {
                require(int(it.key()) >= 0 && int(it.key()) < backgroundComponentCount && it->background.size() == count);
                validSeries(it->corrected, count);
            }
        }
    }
}

QJsonObject SpectroscopySession::capture(const SpectroscopyDialog &d) {
    const auto &page = *d.m_processing;
    SpectroscopySession result;
    result.calibrated = d.m_haveCalibration;
    result.calibration = result.calibrated ? d.m_calibration : d.m_masks;
    result.scans = d.m_scans;
    result.result = d.m_result;
    result.wide = page.m_wide;
    result.stitched = page.m_stitched;
    result.analysisInput = page.m_analysisInput;
    result.referenceWide = page.m_referenceWide;
    result.reference = page.m_reference;
    result.referenceSettings = page.m_referenceSettings;
    result.previews = page.m_previews;
    result.analysis = page.m_analysis;
    result.subtracted = page.hasEnabledBackground() && !page.m_analysis.spectra.isEmpty();

    QJsonObject data;
    if (!result.calibration.images.isEmpty() || result.calibrated || d.m_haveResult ||
        page.hasSpectrumInput() || result.reference)
        data = result.encode();
    data["has_raw"] = d.m_haveResult;
    // Record what produced the saved curves independently of the next run's defaults.
    if (result.calibrated)
        data["elastic_omit_zero_first_applied"] = d.m_calibrationSettings.omitZeroElasticFirstFrame;
    if (d.m_haveResult)
        data["sample_omit_zero_first_applied"] = d.m_resultSettings.omitZeroFirstFrame;
    data["has_corrected"] = result.subtracted;
    data["step"] = d.m_tabs->currentIndex();
    data["scan"] = d.m_scanChoice->currentIndex();
    data["image_source"] = d.m_imageSource->currentIndex();
    data["crystal"] = d.m_crystalChoice->currentIndex();
    data["elastic_view"] = d.m_elasticView->currentIndex();
    data["fit_filter"] = d.m_fitFilter->currentIndex();
    // Older projects use the index before the total-only entry was inserted at 1.
    // Retain that index for old readers and use the stable view/module/crystal key here.
    const int rawIndex = d.m_resultChoice->currentIndex();
    data["raw_view"] = rawIndex > 0 ? rawIndex - 1 : rawIndex;
    if (rawIndex >= 0)
        data["raw_view_key"] = QJsonValue::fromVariant(d.m_resultChoice->currentData());
    data["input_choice"] = page.m_inputCrystal->currentData().toString();
    data["fit_choice"] = page.m_fitCrystal->currentData().toString();
    data["result_choice"] = page.m_resultChoice->currentIndex();
    data["manual_preview"] = d.m_manualCrystalPreview;
    QJsonArray selected;
    for (const auto &row : d.m_inclusion->selectionModel()->selectedRows())
        selected.append(row.row());
    data["selected_rows"] = selected;
    data["compare_selected"] = d.m_compareSelected->isChecked();
    return data;
}

void SpectroscopySession::restore(SpectroscopyDialog &d, const QJsonObject &snapshot) {
    if (snapshot.isEmpty())
        return;
    auto state = decode(snapshot);
    auto &page = *d.m_processing;
    QSignalBlocker processingSignals(&page);
    const auto manual = d.m_manualPages;
    const auto setIndex = [&](QComboBox *combo, const char *key) {
        const int index = snapshot[key].toInt(-1);
        if (index >= 0 && index < combo->count()) {
            const QSignalBlocker block(combo);
            combo->setCurrentIndex(index);
        }
    };
    const auto setChoice = [&](QComboBox *combo, const char *key) {
        const int index = combo->findData(snapshot[key].toString());
        if (index >= 0) {
            const QSignalBlocker block(combo);
            combo->setCurrentIndex(index);
        }
    };

    d.m_masks = state.calibration;
    if (state.calibrated) {
        d.m_masks.scan = {};
        d.m_masks.scan.file = state.calibration.scan.file;
        d.m_masks.scan.energyPath = state.calibration.scan.energyPath;
        d.m_masks.scan.energyKev = state.calibration.scan.energyKev;
        d.m_masks.scan.warnings = state.calibration.scan.warnings;
    }
    if (!d.m_masks.images.isEmpty())
        d.m_masks.fits = QVector<ElasticFit>(75);
    d.m_projection = d.m_masks.images;
    d.m_haveCalibration = state.calibrated;
    if (state.calibrated) {
        d.m_calibration = std::move(state.calibration);
        d.m_calibrationSettings = d.settings();
        d.m_calibrationSettings.omitZeroElasticFirstFrame = snapshot["elastic_omit_zero_first_applied"].toBool(false);
        d.m_extractionSettings = d.m_calibrationSettings;
        d.m_resultSettings = d.m_calibrationSettings;
        d.m_resultSettings.omitZeroFirstFrame = snapshot["sample_omit_zero_first_applied"].toBool(false);
        d.refreshCalibration();
        setIndex(d.m_fitFilter, "fit_filter");
        d.filterFits();
    }
    setIndex(d.m_crystalChoice, "crystal");
    setIndex(d.m_elasticView, "elastic_view");
    d.m_manualCrystalPreview = snapshot["manual_preview"].toBool();
    d.m_scans = std::move(state.scans);
    d.m_haveScans = !d.m_scans.isEmpty();
    {
        QSignalBlocker block(d.m_scanChoice);
        d.m_scanChoice->clear();
        for (const auto &scan : std::as_const(d.m_scans))
            d.m_scanChoice->addItem(QFileInfo(scan.file).fileName());
        setIndex(d.m_scanChoice, "scan");
    }
    d.refreshImages();
    setIndex(d.m_imageSource, "image_source");
    d.refreshImages();
    if (d.m_haveCalibration)
        d.refreshElasticCurve();
    if (d.m_haveScans)
        d.refreshScanCurves();
    d.m_result = std::move(state.result);
    d.m_haveResult = !d.m_result.energyTransferEv.isEmpty();
    if (d.m_haveResult) {
        d.refreshResult();
        const auto key = snapshot["raw_view_key"];
        const int legacy = snapshot["raw_view"].toInt(-1);
        int rawIndex = key.isString() ? d.m_resultChoice->findData(key.toString())
                     : key.isDouble() ? d.m_resultChoice->findData(key.toInt()) : -1;
        if (rawIndex < 0 && legacy >= 0 && legacy < d.m_resultChoice->count() - 1)
            rawIndex = legacy > 0 ? legacy + 1 : legacy;
        if (rawIndex >= 0)
            d.m_resultChoice->setCurrentIndex(rawIndex);
        if (snapshot.contains("selected_rows")) {
            const QSignalBlocker block(d.m_inclusion->selectionModel());
            d.m_inclusion->clearSelection();
            for (const auto &value : snapshot["selected_rows"].toArray()) {
                const auto index = d.m_inclusion->model()->index(value.toInt(-1), 0);
                if (index.isValid())
                    d.m_inclusion->selectionModel()->select(index, QItemSelectionModel::Select | QItemSelectionModel::Rows);
            }
        }
        d.previewSelectedCrystals();
        d.m_compareSelected->setChecked(snapshot["compare_selected"].toBool() && d.m_compareSelected->isEnabled());
        d.refreshResultCurve();
    }

    page.m_wide = std::move(state.wide);
    page.m_stitched = std::move(state.stitched);
    page.m_referenceWide = std::move(state.referenceWide);
    page.m_reference = std::move(state.reference);
    page.m_referenceSettings = std::move(state.referenceSettings);
    page.m_analysisInput = std::move(state.analysisInput);
    page.refreshInput();
    setChoice(page.m_inputCrystal, "input_choice");
    page.refreshInput();
    if (page.m_reference)
        page.showReference();
    // refreshAnalysisInput rebuilds grouping and clears old fit buffers.
    // Restore the saved buffers only after the new targets have been built.
    page.refreshAnalysisInput();
    setChoice(page.m_fitCrystal, "fit_choice");
    page.m_previews = std::move(state.previews);
    page.m_analysis = std::move(state.analysis);
    for (const auto &label : page.m_previews.keys())
        require(page.m_targets.contains(label));
    for (const auto &label : page.m_analysis.spectra.keys())
        require(state.subtracted ? page.m_targets.contains(label) : page.m_current.crystals.contains(label));
    page.refreshAnalysis();
    if (!page.m_analysis.spectra.isEmpty()) {
        page.refreshResultChoices();
        setIndex(page.m_resultChoice, "result_choice");
        page.refreshResult();
    }
    page.refreshButtons();
    d.m_manualPages = manual;
    {
        QScopedValueRollback<bool> restoring(d.m_updating, true);
        d.selectStep(snapshot.value("step").toInt());
    }
    d.refreshState();
    if (d.m_haveResult)
        d.message(state.subtracted ? tr("已恢复原始谱、背景拟合与扣背景谱。") : tr("已恢复标定、扫描和原始谱。"));
}

// Project data is embedded, including results never exported by the user.
// Materialize ordinary full precision tables on demand so that preview,
// channel selection, source fingerprints and import use the same reader as
// every other spectrum. No detector files are needed here.
QStringList SpectroscopySession::comparisonTables(const QJsonObject &snapshot, const QString &directory) {
    if (!snapshot.value("has_raw").toBool())
        return {};
    const auto id = snapshot.value("sha256").toString();
    static const QRegularExpression hash("^[0-9a-f]{64}$");
    require(hash.match(id).hasMatch() && !directory.isEmpty());
    const QDir cache(QDir(directory).filePath(id));
    const QString raw = cache.filePath("spectrum_data.txt");
    const QString corrected = cache.filePath("result_near_edge.txt");
    QStringList files{raw};
    if (snapshot.value("has_corrected").toBool())
        files.append(corrected);
    if (std::all_of(files.cbegin(), files.cend(), [](const auto &path) { return QFileInfo(path).isFile(); }))
        return files;
    const auto data = decode(snapshot);
    require(!data.result.total.isEmpty() && QDir().mkpath(cache.absolutePath()));
    const auto table = [](const QString &path, const QVector<double> &energy, const QVector<double> &total,
                          const QMap<QString, QVector<double>> &columns) {
        QByteArray bytes;
        QTextStream stream(&bytes, QIODevice::WriteOnly);
        stream.setRealNumberPrecision(17);
        stream.setLocale(QLocale::c());
        stream << "Energy Transfer (eV)\tIntensity";
        for (auto it = columns.cbegin(); it != columns.cend(); ++it)
            stream << '\t' << it.key();
        stream << '\n';
        for (qsizetype i = 0; i < energy.size(); ++i) {
            if (!std::isfinite(energy[i]) || !std::isfinite(total[i]))
                continue;
            stream << energy[i] << '\t' << total[i];
            for (const auto &values : columns)
                stream << '\t' << values.at(i);
            stream << '\n';
        }
        stream.flush();
        FileCommit::writeBytes(path, bytes);
    };
    table(raw, data.result.energyTransferEv, data.result.total, data.result.modules);
    if (data.subtracted) {
        const auto &axis = data.analysisInput.energyEv;
        QMap<QString, QVector<double>> channels;
        QVector<double> total(axis.size(), 0.);
        for (auto it = data.analysis.spectra.cbegin(); it != data.analysis.spectra.cend(); ++it) {
            const auto &values = it->total.corrected;
            channels.insert(it.key() + "_corrected", values);
            for (qsizetype i = 0; i < axis.size(); ++i)
                total[i] += values.at(i);
        }
        table(corrected, axis, total, channels);
    }
    return files;
}
