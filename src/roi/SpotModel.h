#pragma once

#include <functional>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace SpotRoi {
constexpr int tileSize = 192;
constexpr int overlap = 56;

struct Parameter {
    std::vector<int64_t> shape;
    std::vector<float> values;
};
using Parameters = std::map<std::string, Parameter>;

// Keep LibTorch out of all Qt translation units. The callback consumes exactly
// one original, full-resolution 192 x 192 probability map before the next tile.
class Model {
  public:
    explicit Model(const Parameters &parameters, int threads);
    ~Model();
    void predict(float *features, const std::function<void(float, const float *)> &consume);

  private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
} // namespace SpotRoi
