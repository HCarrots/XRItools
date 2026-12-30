#include "CompareProject.h"
#include "RootStyle.h"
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
#include <QRegularExpression>
#include <cmath>

namespace compare {
namespace {
constexpr auto projectFormat = ConfigDoc::info(ConfigDoc::Type::CompareProject);
const auto schema = QString::fromLatin1(projectFormat.name);
const QStringList palettes{"blue-red", "teal-violet", "blue-orange", "classic"};
const QStringList legends{"below", "right", "top-left", "top-right", "hidden"};

QJsonArray encodeRange(Range range) {
    return {range.low, range.high};
}

QJsonValue encodeRange(const std::optional<Range> &range) {
    if (range)
        return encodeRange(*range);
    return QJsonValue::Null;
}

QJsonObject encodeNormalization(const Normalization &n) {
    QJsonObject data{{"mode", modeKey(n.mode)}, {"percent", n.percent}, {"edge", encodeRange(n.edge)},
                     {"preEdge", encodeRange(n.preEdge)}, {"postEdge", encodeRange(n.postEdge)},
                     {"baseline", QJsonObject{{"enabled", n.baselineEnabled}, {"range", encodeRange(n.baseline)}}}};
    if (n.e0)
        data["e0_eV"] = *n.e0;
    if (n.postOrder)
        data["postOrder"] = *n.postOrder;
    if (n.larchSampling)
        data["larchSampling"] = true;
    return data;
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
                      NormalizationMode::Peak, NormalizationMode::EdgeStep, NormalizationMode::EdgeJump,
                      NormalizationMode::MeanJump})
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
    result.preEdge = object.optionalRange("preEdge");
    result.postEdge = object.optionalRange("postEdge");
    result.larchSampling = object.boolean("larchSampling");
    if (object.data.contains("e0_eV"))
        result.e0 = object.number("e0_eV", 0);
    if (object.data.contains("postOrder")) {
        const auto order = object.number("postOrder", 0);
        if (order < 0 || order > 2 || order != std::floor(order))
            JsonObject::fail(QStringLiteral("normalization.postOrder"));
        result.postOrder = int(order);
    }
    if (object.data.contains("baseline")) {
        const auto baseline = object.object("baseline");
        result.baselineEnabled = baseline.boolean("enabled");
        result.baseline = baseline.optionalRange("range").value_or(window);
    }
    return result;
}

ComparisonMode decodeComparison(const QString &name) {
    for (auto mode : {ComparisonMode::Overlay, ComparisonMode::Waterfall, ComparisonMode::Ratio, ComparisonMode::Difference})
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

QJsonObject encodeSource(const SourceSnapshot &source) {
    const auto level = source.level == MetadataLevel::Complete ? "complete" :
                       source.level == MetadataLevel::Partial ? "partial" : "inferred";
    QJsonObject fields{{"absolute_path", source.path}, {"mtime", source.modified.toUTC().toString(Qt::ISODateWithMs)},
        {"size", source.size}, {"sha256", QString::fromLatin1(source.sha256)}, {"metadata_level", level}};
    if (!source.contentSha256.isEmpty())
        fields.insert("content_sha256", QString::fromLatin1(source.contentSha256));
    if (!source.edge.isEmpty())
        fields.insert("edge_group", source.edge);
    if (source.edgeConfirmed)
        fields.insert("edge_group_confirmed", true);
    if (source.external)
        fields.insert("external", true);
    if (!source.sample.isEmpty())
        fields.insert("sample_name", source.sample);
    if (source.step)
        fields.insert("energy_step_eV", *source.step);
    if (source.normalizeXrs)
        fields.insert("normalize_xrs", *source.normalizeXrs);
    if (source.normalizeElastic)
        fields.insert("normalize_elastic", *source.normalizeElastic);
    if (!source.modules.isEmpty())
        fields.insert("modules", QJsonArray::fromStringList(source.modules));
    if (!source.scans.isEmpty())
        fields.insert("scans", QJsonArray::fromStringList(source.scans));
    if (!source.module.isEmpty())
        fields.insert("module", source.module);
    if (!source.crystal.isEmpty())
        fields.insert("crystal", source.crystal);
    if (source.crystalConflict)
        fields.insert("crystal_conflict", true);
    if (source.q)
        fields.insert("q_ave_A^-1", *source.q);
    if (source.dq)
        fields.insert("dq_ave_A^-1", *source.dq);
    if (!source.detectorGroup.isEmpty())
        fields.insert("detector_group", source.detectorGroup);
    if (!source.quantity.isEmpty())
        fields.insert("quantity", source.quantity);
    if (!source.description.isEmpty())
        fields.insert("description", source.description);
    return fields;
}

SourceSnapshot decodeSource(const JsonObject &fields) {
    SourceSnapshot source;
    source.path = fields.string("absolute_path");
    source.modified = QDateTime::fromString(fields.string("mtime"), Qt::ISODateWithMs);
    source.size = fields.data.value("size").toInteger(-1);
    source.sha256 = fields.string("sha256").toLatin1();
    static const QRegularExpression digest(QStringLiteral("^[a-f0-9]{64}$"));
    if (!QDir::isAbsolutePath(source.path) || source.size < 0 ||
        !digest.match(QString::fromLatin1(source.sha256)).hasMatch())
        JsonObject::fail(QStringLiteral("source"));
    const auto level = fields.string("metadata_level");
    if (level == "complete")
        source.level = MetadataLevel::Complete;
    else if (level == "partial")
        source.level = MetadataLevel::Partial;
    else if (level != "inferred")
        JsonObject::fail(QStringLiteral("metadata_level"));
    source.contentSha256 = fields.data.value("content_sha256").toString().toLatin1();
    source.edge = fields.data.value("edge_group").toString();
    source.edgeConfirmed = fields.boolean("edge_group_confirmed");
    source.external = fields.boolean("external");
    source.sample = fields.data.value("sample_name").toString();
    source.detectorGroup = fields.data.value("detector_group").toString();
    source.quantity = fields.data.value("quantity").toString();
    source.description = fields.data.value("description").toString();
    if (fields.data.contains("energy_step_eV"))
        source.step = fields.number("energy_step_eV", 0);
    if (fields.data.contains("normalize_xrs"))
        source.normalizeXrs = fields.boolean("normalize_xrs");
    if (fields.data.contains("normalize_elastic"))
        source.normalizeElastic = fields.boolean("normalize_elastic");
    for (const auto &module : fields.data.value("modules").toArray())
        source.modules.append(module.toString());
    for (const auto &scan : fields.data.value("scans").toArray())
        source.scans.append(scan.toString());
    source.module = fields.data.value("module").toString();
    source.crystal = fields.data.value("crystal").toString();
    source.crystalConflict = fields.boolean("crystal_conflict");
    if (fields.data.contains("q_ave_A^-1"))
        source.q = fields.number("q_ave_A^-1", 0);
    if (fields.data.contains("dq_ave_A^-1"))
        source.dq = fields.number("dq_ave_A^-1", 0);
    return source;
}

QJsonArray encodeValues(const QVector<double> &values) {
    QJsonArray array;
    for (auto value : values)
        array.append(value);
    return array;
}

QVector<double> decodeValues(const QJsonArray &array) {
    QVector<double> values;
    values.reserve(array.size());
    for (const auto &value : array) {
        if (!value.isDouble() || !std::isfinite(value.toDouble()))
            JsonObject::fail(QStringLiteral("source_cache"));
        values.append(value.toDouble());
    }
    return values;
}

QJsonObject encodeFile(const SpectrumFile &file) {
    QJsonArray columns;
    for (const auto &values : file.values)
        columns.append(encodeValues(values));
    return {{"energy", encodeValues(file.energy)}, {"channels", QJsonArray::fromStringList(file.channels)},
        {"values", columns}, {"default_channel", file.defaultChannel}, {"step", file.step}, {"skipped", file.skipped}};
}

SpectrumFile decodeFile(const JsonObject &fields) {
    SpectrumFile file;
    file.energy = decodeValues(fields.value("energy", QJsonValue::Array).toArray());
    for (const auto &column : fields.value("channels", QJsonValue::Array).toArray())
        file.channels.append(column.toString());
    for (const auto &column : fields.value("values", QJsonValue::Array).toArray()) {
        auto values = decodeValues(column.toArray());
        if (values.size() != file.energy.size())
            JsonObject::fail(QStringLiteral("source_cache"));
        file.values.append(std::move(values));
    }
    if (file.energy.size() < 2 || file.channels.isEmpty() || file.channels.size() != file.values.size() ||
        std::adjacent_find(file.energy.cbegin(), file.energy.cend(), std::greater_equal<double>()) != file.energy.cend())
        JsonObject::fail(QStringLiteral("source_cache"));
    file.step = fields.number("step", 0);
    file.skipped = fields.data.value("skipped").toInteger();
    file.defaultChannel = fields.data.value("default_channel").toString();
    return file;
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
    case ComparisonMode::Difference: return QStringLiteral("difference");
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
    return decode(document.object(), path, project, error);
}

bool CompareProject::fromState(const QJsonObject &state, CompareProject &project, QString &error) {
    auto data = state;
    data["schema"] = schema;
    data["name"] = QCoreApplication::translate("CompareProject", "数据比较");
    return decode(data, {}, project, error);
}

bool CompareProject::decode(const QJsonObject &value, const QString &path, CompareProject &project, QString &error) {
    const JsonObject root{value};
    if (root.data.value("schema") != schema || root.data.value("version") != projectFormat.version) {
        error = QCoreApplication::translate("CompareProject", "仅支持 xri.compare.project 版本 1。");
        return false;
    }
    try {
        CompareProject loaded;
        loaded.name = root.string("name");
        const auto defaults = root.object("defaults");
        loaded.defaults = {decodeMode(defaults.string("normalization")), defaults.range("window"),
                           width(defaults, loaded.defaults.widthMm)};
        if (loaded.defaults.normalization == NormalizationMode::MeanJump)
            loaded.defaults.normalization = NormalizationMode::EdgeJump;
        if (!defaults.data.contains("figureOptions") && loaded.defaults.widthMm == 86.36)
            loaded.defaults.widthMm = 177.8;
        loaded.activeGroup = root.string("activeGroup");
        for (const auto &entry : root.data.value("attachments").toArray())
            loaded.attachments.append(decodeSource(JsonObject{entry.toObject()}));
        const auto cache = root.data.value("source_cache").toObject();
        QSet<QString> groupIds;
        const QDir directory = QFileInfo(path).absoluteDir();
        for (const auto entry : root.value("groups", QJsonValue::Array).toArray()) {
            const JsonObject object{entry.toObject()};
            EnergyGroup group;
            group.id = uniqueId(object, groupIds);
            group.name = object.string("name");
            group.window = object.range("window");
            group.autoWindow = object.boolean("autoWindow");
            group.unclassified = object.boolean("unclassified");
            group.normalization = decodeNormalization(object.object("normalization"), group.window);
            group.widthMm = width(object, loaded.defaults.widthMm);
            if (object.data.contains("figure")) {
                const auto figure = object.object("figure");
                auto &style = group.figure;
                style.heightMm = figure.number("heightMm", 0);
                style.fontPt = figure.number("fontPt", style.fontPt);
                style.lineScale = figure.number("lineScale", style.lineScale);
                const auto dpi = figure.number("dpi", style.dpi);
                const auto index = legends.indexOf(figure.string("legend"));
                if (index < 0 || dpi < 72 || dpi > 600 || dpi != std::floor(dpi))
                    JsonObject::fail(QStringLiteral("figure"));
                style.dpi = int(dpi);
                style.legend = LegendPosition(index);
                style.caption = figure.boolean("caption");
                if (figure.data.contains("title_en"))
                    style.title = figure.data.value("title_en").toString().simplified();
                if (!style.valid())
                    JsonObject::fail(QStringLiteral("figure"));
            } else if (group.widthMm == 86.36) {
                group.widthMm = 177.8;
            }
            if (object.data.contains("palette")) {
                const auto index = palettes.indexOf(object.string("palette"));
                if (index < 0)
                    JsonObject::fail(QStringLiteral("palette"));
                group.palette = SeriesPalette(index);
            }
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
                if (fields.data.contains("source")) {
                    series.source = decodeSource(fields.object("source"));
                    // Prefer the project-relative path when a project and its data were moved together.
                    if (!series.available && QFileInfo(series.source->path).isFile())
                        series.sourcePath = series.source->path;
                    const auto key = series.dataKey();
                    if (!loaded.sourceCache.contains(key) && cache.contains(key))
                        loaded.sourceCache.insert(key, decodeFile(JsonObject{cache.value(key).toObject()}));
                    if (series.source->inProject() && (series.sourcePath != series.source->path || !loaded.sourceCache.contains(key)))
                        JsonObject::fail(QStringLiteral("source_cache"));
                    series.available = QFileInfo(series.sourcePath).isFile() || loaded.sourceCache.contains(key);
                }
                series.displayName = fields.string("label");
                if (fields.data.contains("legend_en"))
                    series.legend = fields.string("legend_en").simplified();
                series.colorKey = fields.string("color");
                series.marker = fields.string("marker");
                series.offset = fields.number("offset", 0);
                series.energyShiftEv = fields.number("energy_shift_eV", 0);
                const double points = fields.number("smoothing_points", 0);
                const double order = fields.number("smoothing_order", 2);
                if (std::abs(series.energyShiftEv) > 1e6 ||
                    (points != 0 && (points < 5 || points > 51 || std::fmod(points, 2.) != 1.)) ||
                    (order != 2 && order != 3))
                    JsonObject::fail(QStringLiteral("smoothing / energy_shift_eV"));
                series.smoothingWindow = int(points);
                series.smoothingOrder = int(order);
                series.showOriginalPoints = fields.boolean("show_original_points", true);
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
            // Upgrade only an entire untouched old sequence, never individual
            // colors within a hand-styled set.
            if (!object.data.contains("palette")) {
                bool classic = true;
                for (qsizetype i = 0; i < group.series.size(); ++i)
                    if (QColor(group.series[i].colorKey) != RootStyle::seriesColor(i, SeriesPalette::Classic))
                        classic = false;
                if (classic)
                    for (qsizetype i = 0; i < group.series.size(); ++i)
                        group.series[i].colorKey = RootStyle::seriesColor(i).name();
            }
            if (!group.comparison.reference.isEmpty() && !seriesIds.contains(group.comparison.reference))
                JsonObject::fail(QStringLiteral("comparison.reference"));
            loaded.groups.append(std::move(group));
        }
        if (!groupIds.contains(loaded.activeGroup) && !(groupIds.isEmpty() && loaded.activeGroup.isEmpty()))
            JsonObject::fail(QStringLiteral("activeGroup"));
        project = std::move(loaded);
        error.clear();
        return true;
    } catch (const QString &why) {
        error = why;
        return false;
    }
}

QJsonObject CompareProject::encode(const QString &path) const {
    const QDir directory = QFileInfo(path).absoluteDir();
    QJsonArray groupsJson;
    QJsonObject cache;
    for (const auto &group : groups) {
        QJsonArray seriesJson;
        for (const auto &series : group.series) {
            QJsonValue over = QJsonValue::Null;
            if (series.normalizationOverride) {
                auto object = encodeNormalization(series.normalizationOverride->settings);
                object.insert("window", encodeRange(series.normalizationOverride->window));
                over = object;
            }
            auto storedPath = path.isEmpty() ? series.sourcePath : directory.relativeFilePath(series.sourcePath);
            if (!path.isEmpty() && !series.available && !series.originalPath.isEmpty() &&
                QDir::cleanPath(directory.absoluteFilePath(series.originalPath)) == series.sourcePath)
                storedPath = series.originalPath;
            QJsonObject record{{"id", series.id}, {"path", storedPath},
                {"channel", series.channel}, {"label", series.displayName}, {"color", series.colorKey},
                {"marker", series.marker}, {"lineWidth", series.lineWidth}, {"offset", series.offset},
                {"scale", series.scale}, {"visible", series.visible}, {"normalizationOverride", over}};
            if (!series.legend.isEmpty())
                record.insert("legend_en", series.legend);
            if (series.energyShiftEv != 0.)
                record.insert("energy_shift_eV", series.energyShiftEv);
            if (series.smoothingWindow)
                record.insert("smoothing_points", series.smoothingWindow);
            if (series.smoothingOrder != 2)
                record.insert("smoothing_order", series.smoothingOrder);
            if (!series.showOriginalPoints)
                record.insert("show_original_points", false);
            if (series.source) {
                record.insert("source", encodeSource(*series.source));
                const auto key = series.dataKey();
                const auto saved = sourceCache.constFind(key);
                if (saved != sourceCache.cend() && !cache.contains(key))
                    cache.insert(key, encodeFile(*saved));
            }
            seriesJson.append(record);
        }
        groupsJson.append(QJsonObject{{"id", group.id}, {"name", group.name}, {"window", encodeRange(group.window)},
            {"autoWindow", group.autoWindow}, {"unclassified", group.unclassified}, {"widthMm", group.widthMm},
            {"palette", palettes.at(int(group.palette))},
            {"figure", QJsonObject{{"heightMm", group.figure.heightMm}, {"fontPt", group.figure.fontPt},
                {"lineScale", group.figure.lineScale}, {"dpi", group.figure.dpi},
                {"legend", legends.at(int(group.figure.legend))}, {"caption", group.figure.caption},
                {"title_en", group.figure.title}}},
            {"normalization", encodeNormalization(group.normalization)},
            {"comparison", QJsonObject{{"mode", comparisonKey(group.comparison.mode)},
                {"offset", group.comparison.offset}, {"reference", group.comparison.reference},
                {"reverse", group.comparison.reverse}}},
            {"plot", QJsonObject{{"xRange", encodeRange(group.plot.xRange)}, {"yRange", encodeRange(group.plot.yRange)},
                {"logY", group.plot.logY}, {"grid", group.plot.grid}, {"invertX", group.plot.invertX}}},
            {"series", seriesJson}});
    }
    QJsonArray attachmentJson;
    for (const auto &source : attachments)
        attachmentJson.append(encodeSource(source));
    return QJsonObject{{"schema", schema}, {"version", projectFormat.version}, {"name", name},
        {"defaults", QJsonObject{{"normalization", modeKey(defaults.normalization)}, {"figureOptions", true},
            {"window", encodeRange(defaults.window)}, {"widthMm", defaults.widthMm}}},
        {"activeGroup", activeGroup}, {"groups", groupsJson}, {"attachments", attachmentJson}, {"source_cache", cache}};
}

QJsonObject CompareProject::state() const {
    auto value = encode({});
    value.remove("schema");
    value.remove("name");
    return value;
}

bool CompareProject::save(const QString &path, QString &error) const {
    const QJsonDocument document(encode(path));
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
