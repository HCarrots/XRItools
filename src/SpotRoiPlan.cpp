#include "SpotRoiPlan.h"
#include "Save.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <utility>

namespace {
// Only shared pixels count. Bounding boxes of two disjoint masks may intersect.
bool intersect(const CrystalRoi &a, const CrystalRoi &b) {
    if (!a.rect.intersects(b.rect))
        return false;
    if (a.mask.isEmpty() && b.mask.isEmpty())
        return true;
    if (a.mask.isEmpty() || b.mask.isEmpty()) {
        const auto &mask = a.mask.isEmpty() ? b.mask : a.mask;
        const auto &rect = a.mask.isEmpty() ? a.rect : b.rect;
        return std::any_of(mask.cbegin(), mask.cend(), [&](QPoint p) { return rect.contains(p); });
    }
    // CrystalRois guarantees row-major order, so no detector-sized buffer is needed.
    auto i = a.mask.cbegin(), j = b.mask.cbegin();
    while (i != a.mask.cend() && j != b.mask.cend()) {
        if (*i == *j)
            return true;
        if (i->y() < j->y() || (i->y() == j->y() && i->x() < j->x()))
            ++i;
        else
            ++j;
    }
    return false;
}
} // namespace

QString SpotRoiPlan::name(int detector) {
    return detector == 0 ? QStringLiteral("D_LAMBDA") : QStringLiteral("D_MINIPIX");
}

int SpotRoiPlan::index(const QString &detector) {
    return detector == name(0) ? 0 : detector == name(1) ? 1 : -1;
}

QString SpotRoiPlan::scanPath(const QString &file) {
    if (file.trimmed().isEmpty())
        return {};
    const QFileInfo info(QDir::fromNativeSeparators(file));
    const auto canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

SpotRoiPlan::SpotRoiPlan(const QString &source, const QVector<QSize> &sizes)
    : m_source(scanPath(source)), m_sizes{sizes.value(0, QSize(0, 0)), sizes.value(1, QSize(0, 0))} {}

bool SpotRoiPlan::hasAssignments() const {
    return m_rois.count(RoiState::Pending) != m_rois.items().size();
}

bool SpotRoiPlan::empty() const {
    return !hasAssignments() && m_detections[0].report.isEmpty() && m_detections[1].report.isEmpty();
}

SpotRoiPlan::Progress SpotRoiPlan::progress() const {
    Progress p;
    const auto &rows = m_rois.items();
    int lastPending = -1;
    for (int d = 0; d < 2; ++d) {
        for (int i = first(d); i < first(d) + count(d); ++i) {
            const auto &row = rows[i];
            if (row.state == RoiState::Pending) {
                lastPending = i;
                ++p.pending;
                continue;
            }
            ++p.confirmed[d];
            if (row.state != RoiState::Valid)
                continue;
            ++p.valid;
            for (int j = first(d); j < i && p.conflict < 0; ++j) {
                if (rows[j].state == RoiState::Valid && intersect(row, rows[j])) {
                    p.conflict = i;
                    p.issue = tr("%1 的 %2 和 %3 共用像素，请重新匹配。")
                                  .arg(name(d), rows[j].label, row.label);
                }
            }
        }
    }
    if (p.conflict >= 0)
        return p;
    if (size(0).isEmpty() || size(1).isEmpty())
        p.issue = tr("缺少 %1 的探测器尺寸，无法生成双探测器通用 ROI。").arg(name(size(0).isEmpty() ? 0 : 1));
    else if (p.pending == 1)
        p.issue = tr("还需确认 %1。请匹配光斑或明确标记失效。").arg(rows[lastPending].label);
    else if (p.pending)
        p.issue = tr("还需确认 %1 个晶体。请匹配光斑或明确标记失效。").arg(p.pending);
    else if (!p.valid)
        p.issue = tr("至少需要一个有效晶体。");
    return p;
}

QVector<int> SpotRoiPlan::matches(int detector) const {
    QVector<int> result(count(detector), -1);
    const auto &masks = detection(detector).masks;
    for (int i = 0; i < result.size(); ++i) {
        const auto &roi = m_rois.items()[first(detector) + i];
        if (roi.state == RoiState::Valid && !roi.mask.isEmpty())
            result[i] = int(masks.indexOf(roi.mask));
    }
    return result;
}

int SpotRoiPlan::acceptReport(const QJsonObject &object, QString &error) {
    const int d = index(object["detector"].toString());
    const auto shape = object["shape_yx"].toArray();
    if (object["schema"] != ConfigDoc::schema(ConfigDoc::Type::RoiDetection) || d < 0 ||
        shape.size() != 2 || !object["spots"].isArray()) {
        error = tr("请选择自动识别生成的光斑结果。");
        return -1;
    }
    const auto source = scanPath(object["source"].toString());
    if (source.isEmpty() || source != m_source) {
        error = tr("光斑结果不属于当前扫描。请先打开对应的扫描文件。");
        return -1;
    }
    const QSize shapeSize(shape[1].toInt(), shape[0].toInt());
    if (shapeSize.isEmpty() || shapeSize.width() > 4096 || shapeSize.height() > 4096 || shapeSize != size(d)) {
        error = tr("识别结果的尺寸与 %1 不一致。").arg(name(d));
        return -1;
    }
    Detection next;
    const auto spots = object["spots"].toArray();
    for (const auto &value : spots) {
        const auto spot = value.toObject();
        const auto center = spot["centroid_xy"].toArray();
        const int id = spot["id"].toInt();
        auto mask = CrystalRois::decodeMask(spot["mask_runs"].toArray(), shapeSize);
        const double x = center.at(0).toDouble(-1.), y = center.at(1).toDouble(-1.);
        if (id <= 0 || next.ids.contains(id) || mask.isEmpty() || center.size() != 2 ||
            !(x >= 0. && x < shapeSize.width() && y >= 0. && y < shapeSize.height())) {
            error = tr("识别结果中的光斑编号、质心或掩膜无效。");
            return -1;
        }
        next.ids.append(id);
        next.centers.append({x, y});
        next.masks.append(std::move(mask));
    }
    next.report = object;
    m_detections[d] = std::move(next);
    return d;
}

bool SpotRoiPlan::assign(int detector, int row, int spot, QString &error) {
    if (detector < 0 || detector > 1 || row < 0 || row >= count(detector) ||
        spot < 0 || spot >= detection(detector).masks.size())
        return false;
    const auto &candidates = detection(detector);
    const int owner = int(matches(detector).indexOf(spot));
    if (owner >= 0 && owner != row) {
        error = tr("光斑 %1 已匹配 %2。请先清除该晶体的匹配。")
                    .arg(candidates.ids[spot]).arg(m_rois.items()[first(detector) + owner].label);
        return false;
    }
    return m_rois.assignMask(first(detector) + row, candidates.masks[spot], size(detector));
}

bool SpotRoiPlan::assignRectangle(int detector, int row, const QRect &bounds) {
    return detector >= 0 && detector < 2 && row >= 0 && row < count(detector) &&
           m_rois.assign(first(detector) + row, bounds, size(detector));
}

void SpotRoiPlan::clear(int index) {
    m_rois.clear(index);
}

void SpotRoiPlan::invalidate(int index) {
    m_rois.clear(index);
    m_rois.invalidate(index);
}

// Import complementary old single-detector schemes without replacing earlier
// work. Any geometry error or conflicting assignment rejects the whole batch.
bool SpotRoiPlan::merge(const QVector<QByteArray> &plans, QString &error) {
    auto merged = m_rois;
    for (const auto &bytes : plans) {
        auto geometry = m_sizes;
        const auto dims = QJsonDocument::fromJson(bytes).object()["detector_sizes"].toArray();
        for (int d = 0; d < 2; ++d) {
            // Earlier offline exports used 0 x 0 for the unprocessed detector.
            if (dims.at(d).toArray() == QJsonArray{0, 0})
                geometry[d] = QSize(0, 0);
        }
        CrystalRois imported;
        if (!imported.restore(bytes, geometry, &error))
            return false;
        for (int i = 0; i < imported.items().size(); ++i) {
            const auto &other = imported.items()[i];
            if (other.state == RoiState::Pending)
                continue;
            const auto &current = merged.items()[i];
            if (current.state != RoiState::Pending) {
                if (current.state != other.state ||
                    (current.state == RoiState::Valid && (current.rect != other.rect || current.mask != other.mask))) {
                    error = tr("晶体 %1 的设置冲突，未合并。请核对方案或先清除该行。").arg(other.label);
                    return false;
                }
                continue;
            }
            if (other.state == RoiState::Invalid) {
                merged.invalidate(i);
                continue;
            }
            const auto detectorSize = size(i < first(1) ? 0 : 1);
            const bool ok = other.mask.isEmpty() ? merged.assign(i, other.rect, detectorSize)
                                                 : merged.assignMask(i, other.mask, detectorSize);
            if (!ok) {
                error = tr("晶体 %1 的像素超出当前探测器范围。").arg(other.label);
                return false;
            }
        }
    }
    m_rois = std::move(merged);
    return true;
}

QJsonObject SpotRoiPlan::draft() const {
    QJsonArray reports;
    for (const auto &detector : m_detections) {
        if (detector.report.isEmpty())
            continue;
        auto data = detector.report;
        data.remove("source"); // The project relocates scan_path, including across machines.
        reports.append(data);
    }
    return {{"scan_path", m_source}, {"reports", reports},
            {"draft", QJsonDocument::fromJson(m_rois.serialize(m_source, m_sizes)).object()}};
}

bool SpotRoiPlan::restoreDraft(const QJsonObject &entry, QString &error) {
    SpotRoiPlan next(m_source, m_sizes);
    if (scanPath(entry["scan_path"].toString()) != m_source || !entry["reports"].isArray()) {
        error = tr("项目中的自动 ROI 草稿与当前扫描不符。");
        return false;
    }
    const auto bytes = QJsonDocument(entry["draft"].toObject()).toJson(QJsonDocument::Compact);
    if (!next.m_rois.restore(bytes, m_sizes, &error))
        return false;
    const auto reports = entry["reports"].toArray();
    for (const auto &entryValue : reports) {
        auto object = entryValue.toObject();
        const int d = index(object["detector"].toString());
        if (d < 0 || !next.detection(d).report.isEmpty()) {
            error = tr("项目中的探测器记录重复或无效。");
            return false;
        }
        object.insert("source", m_source);
        if (next.acceptReport(object, error) < 0)
            return false;
    }
    *this = std::move(next);
    return true;
}

QByteArray SpotRoiPlan::analysisPlan(QString &error) const {
    error = progress().issue;
    if (!error.isEmpty())
        return {};
    // The exact same representation and decoder are used by spectroscopy.
    const auto bytes = m_rois.serialize(m_source, m_sizes);
    CrystalRois check;
    if (!check.restore(bytes, m_sizes, &error))
        return {};
    return bytes;
}
