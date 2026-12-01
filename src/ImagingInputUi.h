#pragma once
#include "ImagingIO.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <functional>

namespace ImagingInputUi {
inline QString defaultFoilWorkspace() {
    const QString foil = "Data/kapton/target_kapton_55.nxs";
    for (const auto &start : {QDir::currentPath(), QCoreApplication::applicationDirPath()}) {
        QDir location(start);
        for (int depth = 0; depth < 5; ++depth) {
            for (const auto &folder : {location.absolutePath(), location.filePath("workspace")})
                if (QFileInfo(QDir(folder).filePath(foil)).isFile())
                    return QDir(folder).absolutePath();
            if (!location.cdUp())
                break;
        }
    }
    return {};
}

inline QString packagedFoilDirectory() {
    const QString file = "target_kapton_55.calibration.h5";
    const QDir app(QCoreApplication::applicationDirPath());
    const auto installed = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                   "xri-tools/calibration", QStandardPaths::LocateDirectory);
    for (const auto &path : {app.filePath("calibration"), app.filePath("../share/xri-tools/calibration"), installed}) {
        if (!path.isEmpty() && QFileInfo(QDir(path).filePath(file)).isFile() &&
            QFileInfo(QDir(path).filePath("target_kapton_55.roi.json")).isFile())
            return QDir(path).absolutePath();
    }
    return {};
}

inline void withSharedCalibrationCache(QJsonObject &config) {
    auto settings = config.value("spatial_calibration").toObject();
    if (!settings.value("cache_directory").toString().isEmpty())
        return;
    const auto root = WorkspacePaths::root();
    settings["cache_directory"] = root.isEmpty()
                                      ? QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                            .filePath("calibration-cache")
                                      : QDir(root).filePath("imaging/calibration-cache");
    config["spatial_calibration"] = settings;
}

inline QJsonObject defaultConfiguration(bool loadFoil = true) {
    auto config = Imaging::defaults();
    const QString rawFoil = "Data/kapton/target_kapton_55.nxs";
    auto root = WorkspacePaths::root();
    if (root.isEmpty() || !QFileInfo(QDir(root).filePath(rawFoil)).isFile())
        root.clear();
    const auto preset = root.isEmpty() ? packagedFoilDirectory() : QString{};
    if (root.isEmpty() && preset.isEmpty())
        root = defaultFoilWorkspace();
    auto input = config.value("input").toObject();
    auto acquisition = config.value("acquisition").toObject();
    acquisition["calibration_exposure_s"] = .5;
    acquisition["sample_exposure_s"] = .5;
    if (!root.isEmpty()) {
        if (loadFoil)
            input["calibration_nxs"] = QDir(root).filePath(rawFoil);
        const auto roi = QDir(root).filePath("ROI/config/legacy-v4.roi.json");
        if (QFileInfo(roi).isFile())
            input["roi_table"] = roi;
    } else if (!preset.isEmpty()) {
        const auto foil = QDir(preset).filePath("target_kapton_55.calibration.h5");
        input["roi_table"] = QDir(preset).filePath("target_kapton_55.roi.json");
        if (loadFoil) {
            input["calibration_nxs"] = foil;
            try {
                const ImagingH5 file(foil);
                const auto metadata = QJsonDocument::fromJson(file.text("xri_prepared_foil").toUtf8()).object();
                if (metadata["schema"] == "XRI.prepared-foil.v1") {
                    for (const auto &field : {"detector", "monitor", "calibration_exposure_s",
                                              "foil_thickness_mm", "detector_pixel_pitch_mm"})
                        acquisition[field] = metadata[field];
                    config["psf"] = metadata["psf"];
                }
            } catch (const std::exception &) {
                // Input validation reports any unreadable or invalid packaged file.
            }
        }
    }
    config["input"] = input;
    config["acquisition"] = acquisition;
    withSharedCalibrationCache(config);
    return config;
}

inline QComboBox *computeThreads() {
    auto *choice = new QComboBox;
    choice->setObjectName("runtime.threads");
    choice->addItem(QCoreApplication::translate("Compute", "自动"), 0);
    for (const int threads : {1, 2, 4, 8, 16})
        choice->addItem(QString::number(threads), threads);
    choice->setToolTip(QCoreApplication::translate("Compute", "自动 = 默认并发数 − 1"));
    return choice;
}

inline QJsonValue read(QWidget *widget, const QString &key) {
    if (key.startsWith("absorption.") && !widget->isEnabled())
        return Imaging::defaults()["absorption"].toObject().value(key.section('.', 1));
    if (key == "runtime.threads") {
        const auto n = qobject_cast<QComboBox *>(widget)->currentData().toLongLong();
        return n > 0 ? QJsonValue(n) : QJsonValue{};
    }
    if (auto box = qobject_cast<QCheckBox *>(widget))
        return box->isChecked();
    else if (auto combo = qobject_cast<QComboBox *>(widget))
        return combo->currentData().toString();
    else if (auto spin = qobject_cast<QSpinBox *>(widget)) {
        const bool automatic =
            spin->property("automaticLoopCount").toBool() && spin->value() == spin->minimum();
        return automatic ? QJsonValue() : QJsonValue(spin->value());
    } else if (auto edit = qobject_cast<QLineEdit *>(widget)) {
        auto text = edit->text().trimmed();
        int kind = edit->property("fieldKind").toInt();
        if (kind == 1 || kind == 5) {
            if (kind == 5 && text.isEmpty())
                return {};
            bool ok;
            double v = text.toDouble(&ok);
            if (!ok || !std::isfinite(v))
                ImageUtil::fail("Invalid numeric parameter: " + key);
            return v;
        } else if (kind == 2) {
            QJsonArray ids;
            for (const auto &id : text.split(QRegularExpression("[,，;；\\s]+"), Qt::SkipEmptyParts))
                ids.append(id);
            return ids;
        } else if (kind == 3 || kind == 4) {
            if (text.isEmpty() && key == "statistics.background_yz_mm")
                return QJsonArray{};
            QJsonParseError error;
            auto doc = QJsonDocument::fromJson(text.toUtf8(), &error);
            if (error.error != QJsonParseError::NoError || (kind == 3 && !doc.isObject()) ||
                (kind == 4 && !doc.isArray()))
                ImageUtil::fail("Invalid JSON parameter: " + key);
            return kind == 3 ? QJsonValue(doc.object()) : QJsonValue(doc.array());
        } else
            return text;
    }
    return {};
}

inline void write(QWidget *widget, const QJsonValue &configured) {
    const auto key = widget->objectName();
    const auto value = configured.isUndefined() && key.startsWith("absorption.")
                           ? Imaging::defaults()["absorption"].toObject().value(key.section('.', 1))
                           : configured;
    if (auto box = qobject_cast<QCheckBox *>(widget))
        box->setChecked(value.toBool());
    else if (auto combo = qobject_cast<QComboBox *>(widget)) {
        if (combo->objectName() == "runtime.threads") {
            const auto n = value.toInteger();
            int index = combo->findData(n);
            if (index < 0 && n > 0) {
                combo->addItem(QString::number(n), n);
                index = combo->count() - 1;
            }
            combo->setCurrentIndex(std::max(0, index));
        } else
            combo->setCurrentIndex(std::max(0, combo->findData(value.toString())));
    }
    else if (auto spin = qobject_cast<QSpinBox *>(widget))
        spin->setValue(value.toInt(spin->minimum()));
    else if (auto edit = qobject_cast<QLineEdit *>(widget)) {
        int kind = edit->property("fieldKind").toInt();
        if (kind == 5)
            edit->setText(value.isDouble() ? QString::number(value.toDouble(), 'g', 15) : QString{});
        else if (kind == 1)
            edit->setText(value.isNull() ? "0" : QString::number(value.toDouble(), 'g', 15));
        else if (kind == 2) {
            QStringList ids;
            for (auto id : value.toArray())
                ids.append(id.toString());
            edit->setText(ids.join(','));
        } else if (kind == 3)
            edit->setText(QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact)));
        else if (kind == 4)
            edit->setText(QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)));
        else
            edit->setText(value.toString());
    }
}

inline void syncAbsorptionFields(const QMap<QString, QWidget *> &fields) {
    const auto *enabled = qobject_cast<QCheckBox *>(fields.value("absorption.enabled"));
    if (!enabled)
        return;
    const bool on = enabled->isChecked();
    const auto *model = qobject_cast<QComboBox *>(fields.value("absorption.model"));
    const bool table = model->currentData().toString() == "table";
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        if (!it.key().startsWith("absorption.") || it.key() == "absorption.enabled")
            continue;
        const bool requiresTable = it.key() == "absorption.mu_table";
        const bool requiresConstant = it.key() == "absorption.mu_in_per_mm" || it.key() == "absorption.mu_out_per_mm";
        it.value()->setEnabled(on && (!requiresTable || table) && (!requiresConstant || !table));
    }
}

inline QWidget *absorptionControls(QMap<QString, QWidget *> &fields, const std::function<void()> &changed) {
    auto group = new QGroupBox(QCoreApplication::translate("Imaging", "吸收修正"));
    auto form = new QFormLayout(group);
    auto flag = new QCheckBox(QCoreApplication::translate("Imaging", "启用吸收修正"));
    flag->setObjectName("absorption.enabled");
    fields[flag->objectName()] = flag;
    form->addRow(flag);
    auto model = new QComboBox;
    model->setObjectName("absorption.model");
    model->addItem(QCoreApplication::translate("Imaging", "常数"), "constant");
    model->addItem(QCoreApplication::translate("Imaging", "能量表"), "table");
    fields[model->objectName()] = model;
    form->addRow(QCoreApplication::translate("Imaging", "吸收模型"), model);
    auto field = [&](const QString &key, const QString &label, int kind = 5) {
        auto edit = new QLineEdit;
        edit->setObjectName("absorption." + key);
        edit->setProperty("fieldKind", kind);
        fields[edit->objectName()] = edit;
        form->addRow(label, edit);
        QObject::connect(edit, &QLineEdit::textChanged, group, changed);
        return edit;
    };
    field("sample_thickness_mm", QCoreApplication::translate("Imaging", "样品厚度 / mm"));
    field("entry_x_mm", QCoreApplication::translate("Imaging", "入口 X / mm"));
    field("incidence_deg", QCoreApplication::translate("Imaging", "入射角 / °"));
    field("mu_in_per_mm", QCoreApplication::translate("Imaging", "入射吸收系数 / mm⁻¹"));
    field("mu_out_per_mm", QCoreApplication::translate("Imaging", "出射吸收系数 / mm⁻¹"));
    field("mu_table", QCoreApplication::translate("Imaging", "吸收系数表"), 0);
    field("analyzer_kev", QCoreApplication::translate("Imaging", "分析器能量 / keV"));
    field("foil_mu_in_per_mm", QCoreApplication::translate("Imaging", "薄膜入射系数 / mm⁻¹"));
    field("foil_mu_out_per_mm", QCoreApplication::translate("Imaging", "薄膜出射系数 / mm⁻¹"));
    field("crystal_angles_deg", QCoreApplication::translate("Imaging", "晶体散射角 / °"), 3)
        ->setPlaceholderText(QStringLiteral("{\"36_VU-C1\": 45}"));
    field("warn_factor", QCoreApplication::translate("Imaging", "相对因子告警阈值"));
    const auto sync = [&fields, changed] {
        syncAbsorptionFields(fields);
        changed();
    };
    QObject::connect(flag, &QCheckBox::toggled, group, sync);
    QObject::connect(model, &QComboBox::currentIndexChanged, group, sync);
    syncAbsorptionFields(fields);
    return group;
}

template <class AddText, class AddNumber>
void build(QWidget *context, QVBoxLayout *ll, QVBoxLayout *rr, QMap<QString, QWidget *> &fields,
           const QStringList &availableFiles, const AddText &addText, const AddNumber &addNumber,
           const std::function<void()> &changed, const std::function<void(const QString &)> &roiRequested,
           bool showFoilFile = true) {
    auto files = new QGroupBox(QObject::tr("原始文件与ROI"));
    auto ff = new QFormLayout(files);
    auto fileField = [&](const QString &key, const QString &label, bool scan) {
        auto row = new QWidget;
        auto l = new QHBoxLayout(row);
        l->setContentsMargins(0, 0, 0, 0);
        auto edit = new QLineEdit;
        edit->setObjectName(key);
        fields[key] = edit;
        auto choose = new QPushButton(QObject::tr("浏览…"));
        l->addWidget(edit, 1);
        l->addWidget(choose);
        ff->addRow(label, row);
        QObject::connect(edit, &QLineEdit::textChanged, context, changed);
        QObject::connect(
            choose, &QPushButton::clicked, context, [context, &availableFiles, edit, label, scan] {
                const auto title = QObject::tr("选择%1").arg(label);
                auto folder = QFileInfo(edit->text()).absolutePath();
                if (!scan && edit->text().isEmpty()) {
                    const auto workspace = WorkspacePaths::directory(WorkspacePaths::Workflow::Roi,
                                                                     WorkspacePaths::Kind::Config);
                    if (!workspace.isEmpty())
                        folder = workspace;
                }
                const auto path =
                    scan ? WorkflowUi::selectSource(context, availableFiles, edit->text(), title)
                         : QFileDialog::getOpenFileName(context, title, folder,
                                                        "ROI (*.json *.txt *.tsv);;All files (*)");
                if (!path.isEmpty())
                    edit->setText(path);
            });
        return l;
    };
    if (showFoilFile)
        fileField("input.calibration_nxs", QObject::tr("薄膜标定"), true);
    fileField("input.sample_nxs", QObject::tr("样品成像"), true);
    auto roiButtons = fileField("input.roi_table", QObject::tr("ROI 方案 / TSV"), false);
    auto selectRoi = new QPushButton(QObject::tr("选取ROI…"));
    roiButtons->addWidget(selectRoi);
    auto roiNote =
        new QLabel(QObject::tr("按共用方案的逐像素掩膜或矩形取固定像素。旧 TSV 的平移/扩展按表应用。共用 "
                               "ROI 中的失效晶体保持排除；仅使用所选探测器。"));
    roiNote->setWordWrap(true);
    ff->addRow(roiNote);
    ll->addWidget(files);
    selectRoi->setObjectName("SelectImagingInputRoi");
    QObject::connect(selectRoi, &QPushButton::clicked, context,
                     [roiRequested, sample = fields["input.sample_nxs"]] {
                         roiRequested(static_cast<QLineEdit *>(sample)->text().trimmed());
                     });
    auto acq = new QGroupBox(QObject::tr("采集与尺度（沿用原成像归一化）"));
    auto af = new QFormLayout(acq);
    addText(af, "acquisition.detector", QObject::tr("探测器"));
    addText(af, "acquisition.monitor", QObject::tr("入射监测通道"));
    addNumber(af, "acquisition.calibration_exposure_s", QObject::tr("薄膜曝光 / s"));
    addNumber(af, "acquisition.sample_exposure_s", QObject::tr("样品曝光 / s"));
    addNumber(af, "acquisition.foil_thickness_mm", QObject::tr("薄膜厚度 / mm"));
    addNumber(af, "acquisition.detector_pixel_pitch_mm", QObject::tr("探测器像素间距 / mm"));
    auto scanLoops = new QWidget;
    auto loopLayout = new QVBoxLayout(scanLoops);
    loopLayout->setContentsMargins(0, 0, 0, 0);
    auto loopTabs = new QTabWidget;
    loopTabs->setObjectName("ImagingScanLoops");
    loopLayout->addWidget(loopTabs);
    auto addLoops = [context, changed, &fields, loopTabs](const QString &role, const QString &label,
                                                          const QStringList &axes) {
        auto page = new QWidget;
        auto form = new QFormLayout(page);
        auto order = new QComboBox;
        const auto orderKey = "scan_loops." + role + "_order";
        order->setObjectName(orderKey);
        order->addItem(QObject::tr("自动（按文件计划）"), QString());
        auto permutation = axes;
        std::sort(permutation.begin(), permutation.end());
        do {
            order->addItem(permutation.join(QStringLiteral(" → ")), permutation.join(','));
        } while (std::next_permutation(permutation.begin(), permutation.end()));
        fields[orderKey] = order;
        form->addRow(QObject::tr("循环顺序（外 → 内）"), order);
        QObject::connect(order, &QComboBox::currentIndexChanged, context, changed);
        for (const auto &axis : axes) {
            auto points = new QSpinBox;
            const auto key = "scan_loops." + role + '_' + axis.toLower() + "_points";
            points->setObjectName(key);
            points->setRange(1, 100000);
            points->setSpecialValueText(QObject::tr("自动"));
            points->setKeyboardTracking(false);
            points->setProperty("automaticLoopCount", true);
            fields[key] = points;
            form->addRow(QObject::tr("%1 层帧数（扫描点）").arg(axis), points);
            QObject::connect(points, &QSpinBox::valueChanged, context, changed);
        }
        loopTabs->addTab(page, label);
    };
    addLoops("sample", QObject::tr("样品成像"), {"Y", "Z", "DCM"});
    addLoops("calibration", QObject::tr("薄膜标定"), {"X", "DCM"});
    auto loopNote = new QLabel(QObject::tr(
        "手动顺序需与文件的扫描计划一致。各层帧数可单独指定，程序按文件扫描范围和逐帧坐标校验。"));
    loopNote->setWordWrap(true);
    loopLayout->addWidget(loopNote);
    af->addRow(WorkflowUi::disclosure(QObject::tr("扫描循环与各层帧数"), scanLoops));
    addNumber(af, "runtime.chunk_frames", QObject::tr("每批读取帧数（缓存）"), true);
    auto normNote = new QLabel(QObject::tr(
        "每个网格单元使用 Σ计数 / Σ(I0 × 曝光)。I0 必须为正，不取绝对值，也不应用谱学的异常点替换。"));
    normNote->setWordWrap(true);
    af->addRow(normNote);
    ll->addWidget(WorkflowUi::disclosure(QObject::tr("采集与物理尺度"), acq, true));
    auto rois = new QGroupBox(QObject::tr("ROI 编号与标签"));
    auto rf = new QFormLayout(rois);
    addText(rf, "roi.excluded_ids", QObject::tr("排除原编号（逗号分隔）"), 2);
    addText(rf, "roi.label_overrides", QObject::tr("标签修正（JSON）"), 3);
    auto labels =
        new QLabel(QObject::tr("例如排除 31,44，标签修正 {\"35\":\"VU-A3\"}。增益锚点使用 原编号_标签，例如 "
                               "36_VU-C1。默认不猜测占位框或自动更换锚点。"));
    labels->setWordWrap(true);
    rf->addRow(labels);
    rr->addWidget(WorkflowUi::disclosure(QObject::tr("高级：ROI 排除与标签修正"), rois));
}
} // namespace ImagingInputUi
