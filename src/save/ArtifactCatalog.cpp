#include "ArtifactCatalogQt.h"

#include <algorithm>
#include <array>
#include <QStringList>

namespace ArtifactCatalog {
namespace {
constexpr std::string_view placeholders[]{"<stem>", "<name>", "<sha256>", "<label>", "<ts>", "<ext>"};

struct Segment {
    std::string_view text;
    bool variable;
};

Segment next(std::string_view &pattern) {
    if (pattern.front() == '<') {
        const auto end = pattern.find('>');
        const auto field = pattern.substr(0, end == pattern.npos ? pattern.size() : end + 1);
        pattern.remove_prefix(field.size());
        return {field, true};
    }
    const auto literal = pattern.substr(0, pattern.find('<'));
    pattern.remove_prefix(literal.size());
    return {literal, false};
}

bool hex(QChar c) {
    const auto ascii = c.unicode();
    return (ascii >= '0' && ascii <= '9') || (ascii >= 'a' && ascii <= 'f') ||
           (ascii >= 'A' && ascii <= 'F');
}

bool matchSegment(std::string_view pattern, QStringView actual) {
    // Each position records where the preceding pieces can finish. A wildcard
    // consumes one or more characters, without ever crossing a path separator.
    QVector<bool> positions(actual.size() + 1);
    positions[0] = true;
    while (!pattern.empty()) {
        const auto part = next(pattern);
        QVector<bool> advanced(actual.size() + 1);
        if (!part.variable) {
            const QLatin1StringView literal(part.text.data(), qsizetype(part.text.size()));
            for (qsizetype i = 0; i + literal.size() <= actual.size(); ++i)
                if (positions[i] && actual.mid(i, literal.size()) == literal)
                    advanced[i + literal.size()] = true;
        } else if (part.text == "<sha256>") {
            for (qsizetype i = 0; i + 64 <= actual.size(); ++i)
                if (positions[i]) {
                    const auto digest = actual.mid(i, 64);
                    if (std::all_of(digest.begin(), digest.end(), hex))
                        advanced[i + 64] = true;
                }
        } else {
            bool reachable = false;
            for (qsizetype i = 1; i <= actual.size(); ++i) {
                reachable |= positions[i - 1];
                advanced[i] = reachable;
            }
        }
        positions = std::move(advanced);
    }
    return positions.last();
}

int match(std::string_view pattern, QStringView actual) {
    int score = 0;
    while (!pattern.empty()) {
        const auto separator = pattern.find('/');
        const auto slash = actual.indexOf(u'/');
        if ((separator == pattern.npos) != (slash < 0))
            return -1;
        const auto segment = pattern.substr(0, separator);
        const auto data = slash < 0 ? actual : actual.first(slash);
        if (!matchSegment(segment, data))
            return -1;
        auto remaining = segment;
        while (!remaining.empty()) {
            const auto part = next(remaining);
            if (!part.variable)
                score += int(part.text.size()) * 2;
            else if (part.text == "<sha256>")
                ++score;
        }
        if (slash < 0)
            break;
        pattern.remove_prefix(separator + 1);
        actual = actual.sliced(slash + 1);
        score += 2;
    }
    return score;
}

const Artifact *find(QStringView phase, QStringView path, bool resultOnly, bool explicitBundleOutput = false) {
    if (!validRelativePath(path))
        return nullptr;
    const Artifact *best = nullptr;
    int bestScore = -1;
    for (const auto &entry : catalog) {
        if (resultOnly && entry.scope != Scope::Result)
            continue;
        if (phase != QLatin1StringView(entry.phase) && phase != u"any" && QLatin1StringView(entry.phase) != "any")
            continue;
        for (const auto *pattern : {entry.path, entry.alternate,
                resultOnly ? nullptr : entry.legacy[0], resultOnly ? nullptr : entry.legacy[1],
                explicitBundleOutput ? entry.explicitPath : nullptr}) {
            if (!pattern || (resultOnly && entry.manifest == Manifest::Excluded &&
                             entry.schema != Type::Run))
                continue;
            const int score = match(pattern, path);
            if (score > bestScore) {
                best = &entry;
                bestScore = score;
            }
        }
    }
    return best;
}
} // namespace

bool validPattern(std::string_view pattern) {
    if (pattern.empty() || pattern.front() == '/' || pattern.back() == '/')
        return false;
    while (!pattern.empty()) {
        const auto slash = pattern.find('/');
        auto segment = pattern.substr(0, slash);
        if (segment.empty() || segment == "." || segment == "..")
            return false;
        while (!segment.empty()) {
            const auto part = next(segment);
            if (part.variable) {
                if (std::find(std::begin(placeholders), std::end(placeholders), part.text) == std::end(placeholders))
                    return false;
            } else {
                for (const auto c : part.text)
                    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                          c == '_' || c == '-' || c == '.'))
                        return false;
            }
        }
        if (slash == pattern.npos)
            return true;
        pattern.remove_prefix(slash + 1);
    }
    return true;
}

bool validRelativePath(QStringView path) {
    if (path.isEmpty() || path.contains(u'\\') || path.contains(u':') || path.contains(QChar::Null))
        return false;
    for (const auto part : path.split(u'/'))
        if (part.isEmpty() || part == u"." || part == u"..")
            return false;
    return true;
}

const Artifact *matchPath(QStringView phase, QStringView relativePath) { return find(phase, relativePath, false); }
const Artifact *matchResultPath(QStringView phase, QStringView relativePath, bool explicitBundleOutput) {
    return find(phase, relativePath, true, explicitBundleOutput);
}

QVector<const Artifact *> byScope(Scope scope) {
    QVector<const Artifact *> matches;
    for (const auto &entry : catalog)
        if (entry.scope == scope)
            matches.append(&entry);
    return matches;
}

const char *name(Scope value) {
    return std::array{"Config", "Result", "Export", "Cache", "State", "Test"}[int(value)];
}
const char *name(Format value) {
    return std::array{"Hdf5", "Json", "Text", "Tabular", "Png", "Svg", "Pdf", "Gif", "Amira",
                      "BinaryCopy", "Ini", "SettingKey"}[int(value)];
}
const char *name(Manifest value) { return std::array{"Required", "Optional", "Appended", "Excluded"}[int(value)]; }
const char *name(Overwrite value) { return std::array{"Never", "Confirm", "Reuse", "AtomicReplace"}[int(value)]; }
} // namespace ArtifactCatalog
