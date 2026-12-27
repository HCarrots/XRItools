#include "SpotWeights.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace SpotRoi {
namespace {
void require(bool valid) {
    if (!valid)
        throw std::runtime_error("Invalid XRI Mask R-CNN weights. Select the matching .safetensors model.");
}

// The original single-feature-map network has 20 affine layers. Validate every
// name and dimension before any model data reaches a native tensor operator.
std::map<std::string, std::vector<int64_t>> expectedShapes() {
    std::map<std::string, std::vector<int64_t>> shapes;
    const auto layer = [&](const std::string &name, std::vector<int64_t> shape, int bias = 0) {
        shapes.emplace(name + ".bias", std::vector<int64_t>{bias ? bias : shape.front()});
        shapes.emplace(name + ".weight", std::move(shape));
    };
    const int channels[] = {3, 16, 24, 32, 32};
    for (int i = 0; i < 4; ++i) {
        layer("backbone." + std::to_string(3 * i), {channels[i + 1], channels[i], 3, 3});
        layer("backbone." + std::to_string(3 * i + 1), {channels[i + 1]});
    }
    layer("rpn.head.conv.0.0", {32, 32, 3, 3});
    layer("rpn.head.cls_logits", {30, 32, 1, 1});
    layer("rpn.head.bbox_pred", {120, 32, 1, 1});
    layer("roi_heads.box_head.fc6", {96, 800});
    layer("roi_heads.box_head.fc7", {96, 96});
    layer("roi_heads.box_predictor.cls_score", {2, 96});
    layer("roi_heads.box_predictor.bbox_pred", {8, 96});
    for (int i = 0; i < 3; ++i)
        layer("roi_heads.mask_head." + std::to_string(i) + ".0", {32, 32, 3, 3});
    layer("roi_heads.mask_predictor.conv5_mask", {32, 24, 2, 2}, 24);
    layer("roi_heads.mask_predictor.mask_fcn_logits", {2, 24, 1, 1});
    return shapes;
}
} // namespace

Weights readWeights(const QString &path) {
    static_assert(sizeof(float) == 4);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot read Mask R-CNN weights.");
    const auto length = file.read(8);
    require(length.size() == 8);
    const auto headerSize = qFromLittleEndian<quint64>(length.constData());
    require(headerSize > 0 && headerSize <= 1024 * 1024);
    const auto headerData = file.read(qint64(headerSize));
    require(quint64(headerData.size()) == headerSize && headerData.startsWith('{'));
    const auto header = QJsonDocument::fromJson(headerData).object();
    const auto shapes = expectedShapes();
    require(header.size() == qsizetype(shapes.size() + 1));
    const auto metadata = header["__metadata__"].toObject()["xri"].toString().toUtf8();
    const auto info = QJsonDocument::fromJson(metadata).object();
    require(info["schema"].toString() == "xri.roi.maskrcnn.native.v1" &&
            info["checkpoint_schema"].toString() == "xri.roi.maskrcnn.v1" &&
            info["tile"].toInt() == tileSize && info["training"].isArray());
    Weights weights;
    weights.training = info["training"].toArray();
    const qint64 payload = file.size() - file.pos();
    std::vector<std::pair<qint64, qint64>> intervals;
    for (const auto &[name, shape] : shapes) {
        const auto entry = header[QString::fromStdString(name)].toObject();
        const auto dims = entry["shape"].toArray(), range = entry["data_offsets"].toArray();
        require(entry["dtype"].toString() == "F32" && dims.size() == qsizetype(shape.size()) && range.size() == 2);
        for (qsizetype k = 0; k < dims.size(); ++k)
            require(dims.at(k).toInteger(-1) == shape[k]);
        const auto start = range.at(0).toInteger(-1), end = range.at(1).toInteger(-1);
        const qint64 n = std::accumulate(shape.begin(), shape.end(), qint64(1), std::multiplies<qint64>());
        require(start >= 0 && end > start && end <= payload && end - start == n * qint64(sizeof(float)));
        intervals.emplace_back(start, end);
        auto &parameter = weights.parameters[name];
        parameter.shape = shape;
        parameter.values.resize(size_t(n));
        require(file.seek(8 + qint64(headerSize) + start));
        require(file.read(reinterpret_cast<char *>(parameter.values.data()), end - start) == end - start);
#if Q_BYTE_ORDER == Q_BIG_ENDIAN
        qFromLittleEndian<quint32>(parameter.values.data(), n, parameter.values.data());
#endif
        for (float v : parameter.values)
            require(std::isfinite(v));
    }
    std::sort(intervals.begin(), intervals.end());
    qint64 expected = 0;
    for (const auto &[start, end] : intervals) {
        require(start == expected);
        expected = end;
    }
    require(expected == payload);
    return weights;
}
} // namespace SpotRoi
