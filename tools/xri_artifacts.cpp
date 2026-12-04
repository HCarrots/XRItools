#include "save/ArtifactCatalogQt.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <iterator>

namespace {
using namespace ArtifactCatalog;

QByteArray read(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw path + ": " + file.errorString();
    return file.readAll().replace("\r\n", "\n");
}

void write(const QString &path, const QByteArray &body) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(body) != body.size() || !file.commit())
        throw path + ": " + file.errorString();
}

QByteArray jsonToken(const QJsonValue &value) {
    const auto serialized = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return serialized.mid(1, serialized.size() - 2);
}

QJsonValue optional(const char *value, bool utf8 = false) {
    if (!value || !*value)
        return QJsonValue::Null;
    return utf8 ? QString::fromUtf8(value) : QString::fromLatin1(value);
}

QByteArray makeJson() {
    QByteArray result = "[\n";
    for (std::size_t i = 0; i < std::size(catalog); ++i) {
        const auto &entry = catalog[i];
        const auto schema = ConfigDoc::info(entry.schema);
        QJsonArray legacy;
        for (auto path : entry.legacy)
            if (path)
                legacy.append(QString::fromLatin1(path));
        const std::pair<const char *, QJsonValue> fields[]{
            {"scope", name(entry.scope)}, {"phase", entry.phase}, {"role", entry.role},
            {"path", entry.path}, {"format", name(entry.format)},
            {"schema", optional(schema.name)}, {"schema_version", schema.version ? QJsonValue(schema.version) : QJsonValue::Null},
            {"manifest", name(entry.manifest)}, {"overwrite", name(entry.overwrite)},
            {"producer", optional(entry.producer, true)}, {"consumer", optional(entry.consumer, true)},
            {"since", entry.since}, {"legacy", legacy}, {"alternate", optional(entry.alternate)},
            {"explicit_path", optional(entry.explicitPath)},
            {"related_schema", optional(ConfigDoc::info(entry.relatedSchema).name)}, {"doc_zh", optional(entry.docZh, true)},
        };
        result += "  {\n";
        for (std::size_t field = 0; field < std::size(fields); ++field) {
            result += "    \"";
            result += fields[field].first;
            result += "\": ";
            result += jsonToken(fields[field].second);
            result += field + 1 == std::size(fields) ? "\n" : ",\n";
        }
        result += i + 1 == std::size(catalog) ? "  }\n" : "  },\n";
    }
    return result + "]\n";
}

QByteArray schemaCell(const Artifact &entry) {
    const auto primary = ConfigDoc::info(entry.schema);
    QByteArray result = *primary.name ? "`" + QByteArray(primary.name) + "` v" + QByteArray::number(primary.version) : QByteArray("—");
    if (entry.relatedSchema != Type::None)
        result += "<br>`" + QByteArray(ConfigDoc::info(entry.relatedSchema).name) + "`";
    return result;
}

QByteArray makeMarkdown() {
    QByteArray result = "| 作用域 | 流程 | 路径 | 格式 | schema | 清单 | 覆盖 | 产生者 | 读取者 |\n"
                        "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
    for (const auto &entry : catalog) {
        QByteArray paths = "`" + QByteArray(entry.path) + "`";
        if (entry.alternate)
            paths += "<br>`" + QByteArray(entry.alternate) + "`";
        if (entry.explicitPath)
            paths += "<br>手动 `" + QByteArray(entry.explicitPath) + "`";
        for (const auto *path : entry.legacy)
            if (path)
                paths += "<br>旧 `" + QByteArray(path) + "`";
        const QList<QByteArray> cells{name(entry.scope), entry.phase, paths, name(entry.format), schemaCell(entry),
            name(entry.manifest), name(entry.overwrite), entry.producer, entry.consumer};
        result += "| ";
        result += cells.join(" | ");
        result += " |\n";
    }
    return result;
}

QByteArray replaceSection(QByteArray document, const QByteArray &table) {
    constexpr char begin[] = "<!-- BEGIN ARTIFACTS -->";
    constexpr char end[] = "<!-- END ARTIFACTS -->";
    const auto first = document.indexOf(begin);
    const auto last = document.indexOf(end);
    if (first < 0 || last <= first || document.count(begin) != 1 || document.count(end) != 1)
        throw QStringLiteral("docs/data-layout.md needs exactly one BEGIN/END ARTIFACTS section.");
    const auto afterBegin = first + qsizetype(sizeof(begin) - 1);
    document.replace(afterBegin, last - afterBegin, "\n\n" + table + "\n");
    return document;
}

bool compare(const QString &name, const QByteArray &actual, const QByteArray &expected, QTextStream &err) {
    if (actual == expected)
        return true;
    const auto a = actual.split('\n'), b = expected.split('\n');
    qsizetype line = 0;
    while (line < a.size() && line < b.size() && a[line] == b[line])
        ++line;
    err << name << ": first difference at line " << line + 1 << " (repository " << a.size() - 1
        << " lines, generated " << b.size() - 1 << " lines)\n"
        << "  - " << QString::fromUtf8(a.value(line, "<EOF>")) << '\n'
        << "  + " << QString::fromUtf8(b.value(line, "<EOF>")) << '\n';
    return false;
}

int check(const QDir &repo, QTextStream &err) {
    const QTemporaryDir temporary;
    if (!temporary.isValid())
        throw temporary.errorString();
    const auto data = repo.filePath("docs/data-layout.md");
    const auto markdown = read(data);
    const auto generatedJson = temporary.filePath("artifacts.json");
    const auto generatedMarkdown = temporary.filePath("data-layout.md");
    write(generatedJson, makeJson());
    write(generatedMarkdown, replaceSection(markdown, makeMarkdown()));
    const bool jsonOk = compare("docs/artifacts.json", read(repo.filePath("docs/artifacts.json")), read(generatedJson), err);
    const bool markdownOk = compare("docs/data-layout.md", markdown, read(generatedMarkdown), err);
    if (!jsonOk || !markdownOk)
        err << "Regenerate with xri_artifacts --json and xri_artifacts --markdown.\n";
    return jsonOk && markdownOk ? 0 : 1;
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTextStream out(stdout), err(stderr);
    const auto args = app.arguments();
    try {
        if (args.size() == 2 && args[1] == "--markdown") {
            out << QString::fromUtf8(makeMarkdown());
            return 0;
        }
        if (args.size() == 3 && args[1] == "--json") {
            write(args[2], makeJson());
            return 0;
        }
        if (args.size() == 3 && args[1] == "--check")
            return check(QDir(args[2]), err);
        err << "Usage: xri_artifacts --json <path> | --markdown | --check <repo>\n";
        return 2;
    } catch (const QString &error) {
        err << error << '\n';
        return 1;
    }
}
