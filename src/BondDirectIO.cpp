#include "BondDirect.h"
#include "ImagingIO.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>
#include "Save.h"
#include <algorithm>
#include <cmath>
#include <limits>

using namespace ImageUtil;
namespace {
const QString root = QStringLiteral("/entry/bond/direct/");
const QStringList axisNames{"incident_energy_kev", "x_mm", "y_mm", "z_mm"};
constexpr quint64 maxArrayBytes = std::numeric_limits<qsizetype>::max();
constexpr quint64 maxAxisSize = std::numeric_limits<int>::max();

QString message(const char *source) { return QCoreApplication::translate("BondVolume", source); }

quint64 validateShape(const QVector<quint64> &shape) {
    if (shape.size() != 5 || !shape[0] || shape[2] > 4096)
        fail(message("直接分箱结果须为 [晶体, 能量, X, Y, Z]，且 X 不超过 4096 箱。"));
    const auto invalidSize = [] { fail(message("直接分箱结果尺寸无效或超出系统可表示的范围。")); };
    quint64 n = shape[0];
    if (n > maxAxisSize)
        invalidSize();
    for (qsizetype i = 1; i < shape.size(); ++i) {
        const auto axis = shape[i];
        if (axis < 2 || axis > maxAxisSize || n > maxArrayBytes / sizeof(float) / axis)
            invalidSize();
        n *= axis;
    }
    const quint64 one = n / shape[0];
    if (one > maxArrayBytes / sizeof(double))
        invalidSize();
    return one;
}

void checkValues(const QVector<float> &values, quint64 size, const std::atomic_bool &stop) {
    if (quint64(values.size()) != size)
        fail(message("晶体计数率尺寸与坐标轴不一致。"));
    for (qsizetype i = 0; i < values.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        if (!std::isfinite(values[i]) || values[i] < 0.)
            fail(message("晶体计数率包含负值或非有限值。"));
    }
}

void checkAxis(const QVector<double> &v, const std::atomic_bool &stop) {
    for (qsizetype i = 0; i < v.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        if (!std::isfinite(v[i]) || (i && v[i] <= v[i - 1]))
            fail(message("坐标轴必须有限且严格递增。"));
    }
}

void checkTiming(const DirectVolume &v, const QVector<quint64> &dims, const std::atomic_bool &stop) {
    const auto cells = dims[1] * dims[3] * dims[4];
    const auto step = v.diagnostics["x_bin_mm"].toDouble();
    const auto reference = v.diagnostics["I0_ref"].toDouble();
    const auto source = v.diagnostics["geometry_source"].toString();
    const auto median = v.diagnostics["resolution_fwhm_mm_median"];
    const auto maximum = v.diagnostics["resolution_fwhm_mm_max"];
    const bool unknown = (source == "analytic" || source == "table") && median.isNull() && maximum.isNull();
    const bool validResolution = unknown || (median.toDouble() > 0. && std::isfinite(median.toDouble()) &&
                                             maximum.toDouble() >= median.toDouble() && std::isfinite(maximum.toDouble()));
    if (quint64(v.dwell.size()) != cells || quint64(v.dose.size()) != cells ||
        quint64(v.channelCovered.size()) != dims[1] || !(step > 0. && std::isfinite(step)) ||
        !(reference > 0. && std::isfinite(reference)) || !validResolution ||
        !v.diagnostics["monitor_normalized"].isBool() ||
        v.diagnostics["units"].toString().isEmpty())
        fail(message("直接分箱结果的采集时间、X 间距或分辨率元数据无效。"));
    for (qsizetype i = 0; i < v.dwell.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        const bool covered = v.channelCovered[i / qsizetype(dims[3] * dims[4])];
        if (!std::isfinite(v.dwell[i]) || !std::isfinite(v.dose[i]) || v.dwell[i] < 0. || v.dose[i] < 0. ||
            (covered && (v.dwell[i] == 0. || v.dose[i] == 0.)))
            fail(message("该能量点缺少有效采集时间。"));
    }
}

CrystalGeometry decodeCrystal(const QJsonObject &o, bool relative, const std::atomic_bool &stop) {
    auto number = [&](const char *name) { return o[name].toDouble(std::numeric_limits<double>::quiet_NaN()); };
    const auto row = o["row_line"].toArray(), column = o["column_line"].toArray();
    CrystalGeometry crystal{o["key"].toString(), o["label"].toString(), number("q_inv_angstrom"),
                            number("analyzer_kev"), number("angle_deg"), row[0].toDouble(NAN), row[1].toDouble(NAN),
                            column[0].toDouble(NAN), column[1].toDouble(NAN), number("mm_per_pixel"),
                            number("fwhm_mm"), number("trajectory_rms"), {}};
    const auto speed = std::hypot(crystal.rowSlope, crystal.columnSlope);
    if (crystal.key.isEmpty() || crystal.key.contains('/') || crystal.label.isEmpty() ||
        (!o["analyzer_kev"].isNull() && !(crystal.analyzerKev > 0. && std::isfinite(crystal.analyzerKev))) ||
        !(crystal.mmPerPixel > 0. && std::isfinite(crystal.mmPerPixel)) ||
        (!(relative && o["fwhm_mm"].isNull()) && !(crystal.fwhmMm > 0. && std::isfinite(crystal.fwhmMm))) ||
        (!(relative && o["trajectory_rms"].isNull()) &&
         !(crystal.trajectoryRms >= 0. && std::isfinite(crystal.trajectoryRms))) ||
        !(speed > 0. && std::isfinite(speed)) || !std::isfinite(crystal.rowIntercept) ||
        !std::isfinite(crystal.columnIntercept) ||
        (!o["q_inv_angstrom"].isNull() && !(crystal.qInvAngstrom >= 0. && std::isfinite(crystal.qInvAngstrom))) ||
        (!o["angle_deg"].isNull() && !(crystal.angleDeg >= 0. && crystal.angleDeg <= 180.)))
        fail(message("直接分箱结果的晶体几何无效。"));
    const auto pixels = o["pixels_xy"].toArray();
    if (pixels.isEmpty())
        fail(message("直接分箱结果的晶体 ROI 无效。"));
    for (qsizetype i = 0; i < pixels.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        const auto pair = pixels[i].toArray();
        const auto x = pair[0].toInt(-1), y = pair[1].toInt(-1);
        if (pair.size() != 2 || x < 0 || x >= 4096 || y < 0 || y >= 4096)
            fail(message("直接分箱结果的晶体 ROI 无效。"));
        crystal.pixels.append({x, y});
    }
    return crystal;
}

void intermediate(const QString &directory, const DirectVolume &v) {
    const auto foil = v.diagnostics["foil_input"].toObject();
    if (!QDir().mkpath(directory))
        fail(message("无法建立直接分箱中间文件目录。"));
    auto axis = [](const QJsonValue &value) {
        QVector<double> result;
        for (const auto &n : value.toArray())
            result.append(n.toDouble());
        return result;
    };
    auto write = [](ImagingH5 &f, const QString &name, const QVector<double> &data) {
        f.write(name, {quint64(data.size())}, data.constData(), false);
    };
    if (!foil.isEmpty()) {
        ImagingH5 calibration(QDir(directory).filePath("calibration.h5"), true, ConfigDoc::Type::BondCalibration);
        const auto x = axis(foil["x_mm"]), e = axis(foil["incident_energy_kev"]), dwell = axis(foil["dwell_s"]);
        if (dwell.size() != x.size() * e.size())
            fail(message("薄膜标定的采集时间尺寸无效。"));
        write(calibration, "x_mm", x);
        write(calibration, "incident_energy_kev", e);
        calibration.write("dwell", {quint64(x.size()), quint64(e.size())}, dwell.constData());
        calibration.attributes("dwell", {{"units", "s"}, {"axis_order", "X,E"}});
    }
    ImagingH5 sample(QDir(directory).filePath("bond_inputs.h5"), true, ConfigDoc::Type::BondInputs);
    const QVector<quint64> cells{quint64(v.axes[0].size()), quint64(v.axes[2].size()), quint64(v.axes[3].size())};
    sample.write("dwell", cells, v.dwell.constData());
    sample.write("dose", cells, v.dose.constData());
    sample.attributes("dwell", {{"units", "s"}, {"axis_order", "E,Y,Z"}});
    sample.attributes("dose", {{"axis_order", "E,Y,Z"}, {"definition", "sum(exposure_s * I0)"}});
    auto summary = v.diagnostics;
    auto validation = summary.take("input_validation").toObject();
    summary.remove("foil_input");
    for (const auto &key : {"geometry_source", "x_outside_reference", "geometry_reference_comparison", "magnification_fit"})
        if (summary.contains(key))
            validation[key] = summary[key];
    const QDir output(directory);
    saveJson(output.filePath("bond_validation.json"), validation);
    saveJson(output.filePath("bond_summary.json"), summary);
}
}

void BondImaging::saveV2(const QString &path, const DirectVolume &v, const std::atomic_bool &stop) {
    cancel(stop);
    QVector<quint64> dims{quint64(v.crystals.size())};
    for (const auto &axis : v.axes) {
        checkAxis(axis, stop);
        dims.append(quint64(axis.size()));
    }
    const quint64 one = validateShape(dims);
    checkTiming(v, dims, stop);
    if (v.crystals.size() != v.rate.size())
        fail(message("直接分箱结果的晶体几何无效。"));
    for (const auto &rate : v.rate)
        checkValues(rate, one, stop);
    const QFileInfo target(path);
    const auto inputs = target.dir().filePath(target.completeBaseName() + "_inputs");
    const bool withInputs = v.diagnostics.contains("input_validation") || v.diagnostics.contains("foil_input");
    RunDirectory::commitBundle(path, inputs, "ixs", [&](const QString &staged, const QString &stagedInputs) {
      {
        ImagingH5 hd(staged, true, ConfigDoc::Type::BondV2);
        hd.writeFloatVolume(root + "rate", dims, v.rate, stop);
        for (qsizetype i = 0; i < axisNames.size(); ++i)
            hd.write(root + axisNames[i], {dims[i + 1]}, v.axes[i].constData(), false);
        const QVector<quint64> cells{dims[1], dims[3], dims[4]};
        hd.write(root + "dwell", cells, v.dwell.constData());
        hd.write(root + "dose", cells, v.dose.constData());
        QVector<quint64> covered;
        for (auto value : v.channelCovered)
            covered.append(value ? 1 : 0);
        hd.writeUInt(root + "channel_covered", {dims[1]}, covered.constData(), false);
        QJsonArray crystals;
        for (const auto &crystal : v.crystals) {
            cancel(stop);
            crystals.append(BondDirect::crystalJson(crystal, stop));
        }
        auto diagnostics = v.diagnostics;
        diagnostics.remove("timings");
        diagnostics.remove("threads");
        auto config = diagnostics["config"].toObject();
        if (config.contains("runtime")) {
            auto runtime = config["runtime"].toObject();
            runtime.remove("threads");
            config["runtime"] = runtime;
            diagnostics["config"] = config;
        }
        diagnostics["schema"] = ConfigDoc::schema(ConfigDoc::Type::BondV2);
        diagnostics["mode"] = "direct";
        hd.writeText(root + "crystal_json", QString::fromUtf8(QJsonDocument(
            QJsonObject{{"crystals", crystals}, {"diagnostics", diagnostics}}).toJson(QJsonDocument::Compact)));
        QJsonObject attributes{{"schema", ConfigDoc::schema(ConfigDoc::Type::BondV2)}, {"mode", "direct"}, {"axis_order", "A,E,X,Y,Z"}};
        for (const auto &key : {"units", "x_bin_mm", "monitor_normalized", "I0_ref",
                                "resolution_fwhm_mm_median", "resolution_fwhm_mm_max", "geometry_source",
                                "x_coordinate", "anchor", "x_origin_mm", "magnification", "trajectory_angle_deg"})
            if (!diagnostics[key].isNull())
                attributes[key] = diagnostics[key];
        hd.attributes(root.chopped(1), attributes);
        hd.attributes(root + "rate", attributes);
        hd.attributes(root + "dwell", {{"units", "s"}, {"axis_order", "E,Y,Z"}});
        hd.attributes(root + "dose", {{"axis_order", "E,Y,Z"}, {"definition", "sum(exposure_s * I0)"}});
      }
        if (withInputs)
            intermediate(stagedInputs, v);
        cancel(stop);
    }, &stop);
}

DirectVolume BondImaging::loadV2(const QString &path) {
    const std::atomic_bool stop{false};
    return loadV2(path, stop);
}

DirectVolume BondImaging::loadV2(const QString &path, const std::atomic_bool &stop) {
    auto result = tryLoadV2(path, stop);
    if (!result)
        fail(message("该文件不是直接分箱的四维结果。"));
    return std::move(*result);
}

std::optional<DirectVolume> BondImaging::tryLoadV2(const QString &path, const std::atomic_bool &stop) {
    cancel(stop);
    const QFileInfo input(path);
    const auto manifest = input.completeBaseName() + "_inputs/" + RunDirectory::manifestName();
    const auto layout = RunDirectory::openAt(input.absolutePath(), manifest, "ixs");
    layout.path(input.fileName());
    // TODO(v0.7): remove V1 HDF5 detection after the legacy results have been migrated.
    if (layout.legacy && !ImagingH5(path).contains(root.chopped(1)))
        return std::nullopt;
    const auto node = HdfFile::inspect(path, root + "rate");
    const auto &dims = node.dims;
    const quint64 one = validateShape(dims);
    ImagingH5 hd(path);
    DirectVolume v;
    auto readExpected = [&](const QString &name, const QVector<quint64> &expected, const char *error) {
        const auto dataset = root + name;
        if (HdfFile::inspect(path, dataset).dims != expected)
            fail(message(error));
        return hd.read(dataset);
    };
    for (qsizetype i = 0; i < axisNames.size(); ++i) {
        auto axis = readExpected(axisNames[i], {dims[i + 1]}, "直接分箱结果的坐标尺寸无效。");
        checkAxis(axis, stop);
        v.axes.append(std::move(axis));
    }
    const QVector<quint64> cells{dims[1], dims[3], dims[4]};
    v.dwell = readExpected("dwell", cells, "直接分箱结果的采集时间尺寸无效。");
    v.dose = readExpected("dose", cells, "直接分箱结果的剂量尺寸无效。");
    const auto covered = readExpected("channel_covered", {dims[1]}, "直接分箱结果的能量覆盖尺寸无效。");
    for (qsizetype i = 0; i < covered.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        if (covered[i] != 0 && covered[i] != 1)
            fail(message("直接分箱结果的能量覆盖标记无效。"));
        v.channelCovered.append(covered[i] == 1);
    }
    const auto metadata = QJsonDocument::fromJson(hd.text(root + "crystal_json").toUtf8()).object();
    v.diagnostics = metadata["diagnostics"].toObject();
    const auto crystals = metadata["crystals"].toArray();
    if (v.diagnostics["schema"] != ConfigDoc::schema(ConfigDoc::Type::BondV2) || v.diagnostics["mode"] != "direct" ||
        quint64(crystals.size()) != dims[0])
        fail(message("无法识别四维结果版本。"));
    checkTiming(v, dims, stop);
    QSet<QString> keys;
    for (qsizetype i = 0; i < crystals.size(); ++i) {
        cancel(stop);
        const auto source = v.diagnostics["geometry_source"].toString();
        auto crystal = decodeCrystal(crystals[i].toObject(), source == "analytic" || source == "table", stop);
        if (keys.contains(crystal.key))
            fail(message("直接分箱结果的晶体编号重复。"));
        keys.insert(crystal.key);
        v.crystals.append(std::move(crystal));
        auto values = hd.readFloatVolumeSlice(root + "rate", dims, i, stop);
        checkValues(values, one, stop);
        v.rate.append(std::move(values));
    }
    return v;
}
