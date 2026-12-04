#include "CompareProject.h"
#include "save/ConfigType.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QUuid>
#include <cmath>

namespace compare {
namespace {
const auto schema = QString::fromLatin1(ConfigDoc::info(ConfigDoc::Type::CompareProject).name);

QJsonArray encodeRange(Range range) {
    return {range.low, range.high};
}

QJsonValue encodeRange(const std::optional<Range> &range) {
    if (range)
        return encodeRange(*range);
    return QJsonValue::Null;
}

QJsonObject encodeNormalization(const Normalization &n) {
    return {{"mode", modeKey(n.mode)}, {"percent", n.percent}, {"edge", encodeRange(n.edge)},
            {"baseline", QJsonObject{{"enabled", n.baselineEnabled}, {"range", encodeRange(n.baseline)}}}};
}

struct JsonObject {
    QJsonObject data;

    QJsonValue value(const QString &key, QJsonValue::Type type) const {
        const auto result = data.value(key);
        if (result.type() != type)
            fail(key);
        return result;
    }

    static void fail(const QString &key) {
        throw QCoreApplication::translate("CompareProject", "项目字段无效：%1").arg(key);
    }

    QString string(const QString &key) const { return value(key, QJsonValue::String).toString(); }

    bool boolean(const QString &key, bool fallback = false) const {
        return data.contains(key) ? value(key, QJsonValue::Bool).toBool() : fallback;
    }

    double number(const QString &key, double fallback) const {
        if (!data.contains(key))
            return fallback;
        const double result = value(key, QJsonValue::Double).toDouble();
        if (!std::isfinite(result))
            fail(key);
        return result;
    }

    JsonObject object(const QString &key) const { return {value(key, QJsonValue::Object).toObject()}; }

    Range range(const QString &key) const {
        const auto array = value(key, QJsonValue::Array).toArray();
        if (array.size() != 2 || !array[0].isDouble() || !array[1].isDouble())
            fail(key);
        const Range result{array[0].toDouble(), array[1].toDouble()};
        if (!result.valid())
            fail(key);
        return result;
    }

    std::optional<Range> optionalRange(const QString &key) const {
        const auto field = data.value(key);
        if (field.isNull() || field.isUndefined())
            return std::nullopt;
        return range(key);
    }
};

NormalizationMode decodeMode(const QString &name) {
    for (auto mode : {NormalizationMode::None, NormalizationMode::Area,
                      NormalizationMode::Peak, NormalizationMode::EdgeStep})
        if (modeKey(mode) == name)
            return mode;
    JsonObject::fail(QStringLiteral("normalization.mode"));
    return NormalizationMode::None;
}

Normalization decodeNormalization(const JsonObject &object, Range window) {
    Normalization result;
    result.mode = decodeMode(object.string("mode"));
    result.percent = object.boolean("percent");
    result.edge = object.optionalRange("edge").value_or(window);
    if (object.data.contains("baseline")) {
        const auto baseline = object.object("baseline");
        result.baselineEnabled = baseline.boolean("enabled");
        result.baseline = baseline.optionalRange("range").value_or(window);
    }
    return result;
}

ComparisonMode decodeComparison(const QString &name) {
    for (auto mode : {ComparisonMode::Overlay, ComparisonMode::Waterfall, ComparisonMode::Ratio})
        if (comparisonKey(mode) == name)
            return mode;
    JsonObject::fail(QStringLiteral("comparison.mode"));
    return ComparisonMode::Overlay;
}

QString uniqueId(const JsonObject &object, QSet<QString> &ids) {
    const auto id = object.string("id");
    if (id.isEmpty() || ids.contains(id))
        JsonObject::fail(QStringLiteral("id"));
    ids.insert(id);
    return id;
}

double width(const JsonObject &object, double fallback) {
    const double result = object.number("widthMm", fallback);
    if (result < 30 || result > 400)
        JsonObject::fail(QStringLiteral("widthMm"));
    return result;
}
} // namespace

QString newId() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString comparisonKey(ComparisonMode mode) {
    switch (mode) {
    case ComparisonMode::Overlay: return QStringLiteral("overlay");
    case ComparisonMode::Waterfall: return QStringLiteral("waterfall");
    case ComparisonMode::Ratio: return QStringLiteral("ratio");
    }
    return {};
}

CompareProject CompareProject::create(const QString &name) {
    CompareProject project;
    project.name = name;
    project.addGroup();
    return project;
}

EnergyGroup &CompareProject::addGroup() {
    EnergyGroup group;
    group.id = newId();
    group.name = QCoreApplication::translate("CompareProject", "能区组 %1").arg(groups.size() + 1);
    group.window = defaults.window;
    group.autoWindow = true;
    group.widthMm = defaults.widthMm;
    group.normalization.mode = defaults.normalization;
    group.normalization.edge = group.normalization.baseline =
        {group.window.low, group.window.low + (group.window.high - group.window.low) / 6};
    groups.append(group);
    activeGroup = group.id;
    return groups.last();
}

bool CompareProject::load(const QString &path, CompareProject &project, QString &error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    QJsonParseError parse;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !document.isObject()) {
        error = QCoreApplication::translate("CompareProject", "项目 JSON 无效：%1").arg(parse.errorString());
        return false;
    }
    const JsonObject root{document.object()};
    if (root.data.value("schema") != schema || root.data.value("version") != ConfigDoc::info(ConfigDoc::Type::CompareProject).version) {
        error = QCoreApplication::translate("CompareProject", "仅支持 xri.compare.project 版本 1。");
        return false;
    }
    try {
        CompareProject loaded;
        loaded.name = root.string("name");
        const auto defaults = root.object("defaults");
        loaded.defaults = {decodeMode(defaults.string("normalization")), defaults.range("window"),
                           width(defaults, loaded.defaults.widthMm)};
        loaded.activeGroup = root.string("activeGroup");
        QSet<QString> groupIds;
        const QDir directory = QFileInfo(path).absoluteDir();
        for (const auto entry : root.value("groups", QJsonValue::Array).toArray()) {
            const JsonObject object{entry.toObject()};
            EnergyGroup group;
            group.id = uniqueId(object, groupIds);
            group.name = object.string("name");
            group.window = object.range("window");
            group.autoWindow = object.boolean("autoWindow");
            group.normalization = decodeNormalization(object.object("normalization"), group.window);
            group.widthMm = width(object, loaded.defaults.widthMm);
            const auto comparison = object.object("comparison");
            group.comparison = {decodeComparison(comparison.string("mode")), comparison.number("offset", .05),
                comparison.data.value("reference").toString(), comparison.boolean("reverse")};
            const auto plot = object.object("plot");
            group.plot = {plot.optionalRange("xRange"), plot.optionalRange("yRange"),
                plot.boolean("logY"), plot.boolean("grid"), plot.boolean("invertX")};
            if (group.plot.logY && group.plot.yRange && group.plot.yRange->low <= 0)
                JsonObject::fail(QStringLiteral("plot.yRange"));
            QSet<QString> seriesIds;
            for (const auto seriesEntry : object.value("series", QJsonValue::Array).toArray()) {
                const JsonObject fields{seriesEntry.toObject()};
                SpectrumSeries series;
                series.id = uniqueId(fields, seriesIds);
                const auto source = fields.string("path");
                if (source.isEmpty())
                    JsonObject::fail(QStringLiteral("path"));
                series.originalPath = source;
                series.sourcePath = QDir::cleanPath(directory.absoluteFilePath(source));
                series.available = QFileInfo(series.sourcePath).isFile();
                series.channel = fields.string("channel");
                series.displayName = fields.string("label");
                series.colorKey = fields.string("color");
                series.marker = fields.string("marker");
                series.offset = fields.number("offset", 0);
                series.scale = fields.number("scale", 1);
                series.lineWidth = fields.number("lineWidth", 2);
                if (!(series.lineWidth > 0 && series.lineWidth <= 20))
                    JsonObject::fail(QStringLiteral("lineWidth"));
                series.visible = fields.boolean("visible", true);
                const auto settings = fields.data.value("normalizationOverride");
                if (!settings.isUndefined() && !settings.isNull()) {
                    const auto over = fields.object("normalizationOverride");
                    const auto window = over.optionalRange("window").value_or(group.window);
                    series.normalizationOverride = SeriesNormalization{window, decodeNormalization(over, window)};
                }
                group.series.append(std::move(series));
            }
            if (!group.comparison.reference.isEmpty() && !seriesIds.contains(group.comparison.reference))
                JsonObject::fail(QStringLiteral("comparison.reference"));
            loaded.groups.append(std::move(group));
        }
        if (!groupIds.contains(loaded.activeGroup))
            JsonObject::fail(QStringLiteral("activeGroup"));
        project = std::move(loaded);
        error.clear();
        return true;
    } catch (const QString &why) {
        error = why;
        return false;
    }
}

bool CompareProject::save(const QString &path, QString &error) const {
    const QDir directory = QFileInfo(path).absoluteDir();
    QJsonArray groupsJson;
    for (const auto &group : groups) {
        QJsonArray seriesJson;
        for (const auto &series : group.series) {
            QJsonValue over = QJsonValue::Null;
            if (series.normalizationOverride) {
                auto object = encodeNormalization(series.normalizationOverride->settings);
                object.insert("window", encodeRange(series.normalizationOverride->window));
                over = object;
            }
            auto storedPath = directory.relativeFilePath(series.sourcePath);
            if (!series.available && !series.originalPath.isEmpty() &&
                QDir::cleanPath(directory.absoluteFilePath(series.originalPath)) == series.sourcePath)
                storedPath = series.originalPath;
            seriesJson.append(QJsonObject{{"id", series.id}, {"path", storedPath},
                {"channel", series.channel}, {"label", series.displayName}, {"color", series.colorKey},
                {"marker", series.marker}, {"lineWidth", series.lineWidth}, {"offset", series.offset},
                {"scale", series.scale}, {"visible", series.visible}, {"normalizationOverride", over}});
        }
        groupsJson.append(QJsonObject{{"id", group.id}, {"name", group.name}, {"window", encodeRange(group.window)},
            {"autoWindow", group.autoWindow}, {"widthMm", group.widthMm},
            {"normalization", encodeNormalization(group.normalization)},
            {"comparison", QJsonObject{{"mode", comparisonKey(group.comparison.mode)},
                {"offset", group.comparison.offset}, {"reference", group.comparison.reference},
                {"reverse", group.comparison.reverse}}},
            {"plot", QJsonObject{{"xRange", encodeRange(group.plot.xRange)}, {"yRange", encodeRange(group.plot.yRange)},
                {"logY", group.plot.logY}, {"grid", group.plot.grid}, {"invertX", group.plot.invertX}}},
            {"series", seriesJson}});
    }
    const QJsonDocument document(QJsonObject{{"schema", schema}, {"version", ConfigDoc::info(ConfigDoc::Type::CompareProject).version}, {"name", name},
        {"defaults", QJsonObject{{"normalization", modeKey(defaults.normalization)},
            {"window", encodeRange(defaults.window)}, {"widthMm", defaults.widthMm}}},
        {"activeGroup", activeGroup}, {"groups", groupsJson}});
    QSaveFile file(path);
    const QByteArray bytes = document.toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    error.clear();
    return true;
}
} // namespace compare
