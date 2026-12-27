#include "SpotModel.h"
#include <ATen/ATen.h>
#include <ATen/Parallel.h>
#include <c10/core/InferenceMode.h>
#include <torchvision/csrc/ops/nms.h>
#include <torchvision/csrc/ops/roi_align.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace SpotRoi {
namespace {
using at::Tensor;

Tensor makeAnchors() {
    const auto sizes = at::tensor({6.f, 12.f, 24.f, 40.f, 64.f, 96.f});
    const auto ratio = at::sqrt(at::tensor({.2f, .5f, 1.f, 2.f, 5.f}));
    const auto w = (at::reciprocal(ratio).unsqueeze(1) * sizes).reshape({-1});
    const auto h = (ratio.unsqueeze(1) * sizes).reshape({-1});
    const auto base = at::round(at::stack({-w, -h, w, h}, 1) / 2);
    constexpr int side = tileSize / 4;
    const auto axis = at::arange(side, at::kInt) * 4;
    const auto x = axis.repeat({side});
    const auto y = axis.unsqueeze(1).expand({side, side}).reshape({-1});
    const auto shifts = at::stack({x, y, x, y}, 1);
    return (shifts.unsqueeze(1) + base.unsqueeze(0)).reshape({-1, 4});
}

Tensor decode(const Tensor &offsets, const Tensor &boxes, double centerWeight, double sizeWeight) {
    const auto width = (boxes.select(1, 2) - boxes.select(1, 0)).unsqueeze(1);
    const auto height = (boxes.select(1, 3) - boxes.select(1, 1)).unsqueeze(1);
    const auto centerX = boxes.select(1, 0).unsqueeze(1) + .5 * width;
    const auto centerY = boxes.select(1, 1).unsqueeze(1) + .5 * height;
    const auto delta = [&](int i) { return offsets.slice(1, i, offsets.size(1), 4); };
    const auto x = (delta(0) / centerWeight) * width + centerX;
    const auto y = (delta(1) / centerWeight) * height + centerY;
    const auto limit = std::log(1000. / 16.);
    const auto w = .5 * (at::exp(at::clamp_max(delta(2) / sizeWeight, limit)) * width);
    const auto h = .5 * (at::exp(at::clamp_max(delta(3) / sizeWeight, limit)) * height);
    return at::stack({x - w, y - h, x + w, y + h}, 2);
}

Tensor largeEnough(const Tensor &boxes, double minSize) {
    return ((boxes.select(1, 2) - boxes.select(1, 0)) >= minSize) &
           ((boxes.select(1, 3) - boxes.select(1, 1)) >= minSize);
}

Tensor pool(const Tensor &map, const Tensor &boxes, int size) {
    // A single feature map at stride four and a single image in each batch.
    const auto batch = at::zeros({boxes.size(0), 1}, boxes.options());
    return vision::ops::roi_align(map, at::cat({batch, boxes}, 1), .25, size, size, 2, false);
}

struct Detections {
    Tensor boxes, scores;
};

// Preserve the one-pixel border and inclusive integer end points used by
// torchvision's paste_masks_in_image. Upsampling happens before cropping.
void pasteMasks(const Tensor &masks, const Detections &result,
                const std::function<void(float, const float *)> &consume) {
    const auto &boxes = result.boxes;
    const double scale = double(masks.size(-1) + 2) / masks.size(-1);
    const auto centers = (boxes.slice(1, 2, 4) + boxes.slice(1, 0, 2)) * .5;
    const auto half = (boxes.slice(1, 2, 4) - boxes.slice(1, 0, 2)) * .5 * scale;
    const auto expanded = at::cat({centers - half, centers + half}, 1).to(at::kLong);
    const auto padded = at::constant_pad_nd(masks, {1, 1, 1, 1}, 0);
    const auto coords = expanded.accessor<int64_t, 2>();
    const auto confidence = result.scores.accessor<float, 1>();
    for (int64_t i = 0; i < boxes.size(0); ++i) {
        const int x = int(coords[i][0]), y = int(coords[i][1]);
        const int right = int(coords[i][2]) + 1, bottom = int(coords[i][3]) + 1;
        const int w = std::max(right - x, 1), h = std::max(bottom - y, 1);
        const auto resized = at::upsample_bilinear2d(padded.slice(0, i, i + 1), {h, w}, false);
        auto tile = at::zeros({tileSize, tileSize}, masks.options());
        const int left = std::max(0, x), top = std::max(0, y);
        const int xEnd = std::min(tileSize, right), yEnd = std::min(tileSize, bottom);
        if (left < xEnd && top < yEnd) {
            tile.slice(0, top, yEnd).slice(1, left, xEnd).copy_(
                resized[0][0].slice(0, top - y, yEnd - y).slice(1, left - x, xEnd - x));
        }
        consume(confidence[i], tile.const_data_ptr<float>());
    }
}
} // namespace

struct Model::Impl {
    std::map<std::string, Tensor> tensors;
    Tensor anchors;

    Tensor conv(const Tensor &input, const std::string &name, int stride = 1, int padding = 1) const {
        return at::conv2d(input, tensors.at(name + ".weight"), tensors.at(name + ".bias"),
                          at::IntArrayRef{stride, stride}, at::IntArrayRef{padding, padding});
    }

    Tensor linear(const Tensor &input, const std::string &name) const {
        return at::linear(input, tensors.at(name + ".weight"), tensors.at(name + ".bias"));
    }

    Tensor backbone(Tensor input) const {
        for (int i = 0; i < 4; ++i) {
            const auto norm = "backbone." + std::to_string(i * 3 + 1);
            input = conv(input, "backbone." + std::to_string(i * 3), i < 2 ? 2 : 1);
            input = at::group_norm(input, 4, tensors.at(norm + ".weight"), tensors.at(norm + ".bias"), 1e-5);
            input = at::silu(input);
        }
        return input;
    }

    Tensor proposals(const Tensor &map) const {
        const auto hidden = at::relu(conv(map, "rpn.head.conv.0.0"));
        const auto objectness = conv(hidden, "rpn.head.cls_logits", 1, 0).permute({0, 2, 3, 1}).reshape({1, -1});
        const auto deltas = conv(hidden, "rpn.head.bbox_pred", 1, 0).permute({0, 2, 3, 1}).reshape({-1, 4});
        const auto decoded = decode(deltas, anchors, 1., 1.).squeeze(1);
        const auto top = std::get<1>(at::topk(objectness, 500, 1)).squeeze(0);
        const auto boxes = at::clamp(decoded.index_select(0, top), 0., tileSize);
        const auto scores = at::sigmoid(objectness.squeeze(0).index_select(0, top));
        const auto valid = at::nonzero(largeEnough(boxes, 1.e-3) & (scores >= 0.)).reshape({-1});
        const auto filtered = boxes.index_select(0, valid);
        const auto keep = vision::ops::nms(filtered, scores.index_select(0, valid), .7).slice(0, 0, 160);
        return filtered.index_select(0, keep);
    }

    Detections classify(const Tensor &map, const Tensor &proposals) const {
        auto hidden = pool(map, proposals, 5).flatten(1);
        hidden = at::relu(linear(hidden, "roi_heads.box_head.fc6"));
        hidden = at::relu(linear(hidden, "roi_heads.box_head.fc7"));
        const auto logits = linear(hidden, "roi_heads.box_predictor.cls_score");
        const auto offsets = linear(hidden, "roi_heads.box_predictor.bbox_pred");
        const auto boxes = at::clamp(decode(offsets, proposals, 10., 5.), 0., tileSize).select(1, 1);
        const auto scores = at::softmax(logits, -1).select(1, 1);
        const auto valid = at::nonzero((scores > .03) & largeEnough(boxes, 1.e-2)).reshape({-1});
        const auto filtered = boxes.index_select(0, valid);
        const auto confidence = scores.index_select(0, valid);
        if (valid.numel() == 0)
            return {filtered, confidence};
        // batched_nms offsets each box by label * (max_coordinate + 1).
        // Retain even the single foreground class offset for the same rounding.
        const auto shifted = filtered + (filtered.max() + 1.);
        const auto keep = vision::ops::nms(shifted, confidence, .5).slice(0, 0, 70);
        return {filtered.index_select(0, keep), confidence.index_select(0, keep)};
    }

    Tensor masks(const Tensor &map, const Tensor &boxes) const {
        auto hidden = pool(map, boxes, 10);
        for (int i = 0; i < 3; ++i)
            hidden = at::relu(conv(hidden, "roi_heads.mask_head." + std::to_string(i) + ".0"));
        hidden = at::relu(at::conv_transpose2d(hidden, tensors.at("roi_heads.mask_predictor.conv5_mask.weight"),
                                              tensors.at("roi_heads.mask_predictor.conv5_mask.bias"), {2, 2}));
        const auto logits = conv(hidden, "roi_heads.mask_predictor.mask_fcn_logits", 1, 0);
        return at::sigmoid(logits).slice(1, 1, 2).contiguous();
    }
};

Model::Model(const Parameters &parameters, int threads) : m_impl(std::make_unique<Impl>()) {
    at::set_num_threads(threads);
    at::set_num_interop_threads(1);
    for (const auto &[name, parameter] : parameters) {
        auto tensor = at::empty(parameter.shape, at::kFloat);
        if (tensor.numel() != int64_t(parameter.values.size()))
            throw std::runtime_error("Invalid weight size.");
        std::memcpy(tensor.data_ptr(), parameter.values.data(), parameter.values.size() * sizeof(float));
        m_impl->tensors.emplace(name, std::move(tensor));
    }
    m_impl->anchors = makeAnchors();
}

Model::~Model() = default;

void Model::predict(float *features, const std::function<void(float, const float *)> &consume) {
    c10::InferenceMode guard;
    // Each tile is already padded to 192 x 192. The original transform
    // uses zero mean, unit standard deviation and min_size = max_size = 192.
    const auto tile = at::from_blob(features, {1, 3, tileSize, tileSize}, at::kFloat);
    const auto map = m_impl->backbone(tile);
    const auto regions = m_impl->proposals(map);
    if (regions.size(0) == 0)
        return;
    const auto result = m_impl->classify(map, regions);
    if (result.boxes.size(0))
        pasteMasks(m_impl->masks(map, result.boxes), result, consume);
}
} // namespace SpotRoi
