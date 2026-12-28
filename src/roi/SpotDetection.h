#pragma once

#include "SpotModel.h"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <functional>
#include <vector>

namespace SpotRoi {
struct Image {
    const double *data;
    int width, height;
};

struct Instance {
    float score;
    std::vector<int> pixels; // Sorted, zero-based, row-major indices in the full image
    bool clipped;
};

using Consume = std::function<void(float, const float *)>;
using Predict = std::function<void(float *, const Consume &)>;
using Progress = std::function<void(int, int)>;

std::vector<float> features(Image image);
std::vector<Instance> detect(const std::vector<float> &features, int width, int height,
                             float score, float maskThreshold, const Predict &predict, const Progress &progress = {});
QJsonObject measure(Image image, const Instance &spot, const double *background = nullptr);
QJsonArray report(Image image, const std::vector<float> &features, const std::vector<Instance> &instances,
                  QImage &preview, bool annotate = true, const double *background = nullptr);
} // namespace SpotRoi
