#pragma once
#include <QJsonObject>
#include <QPointF>
#include <QString>
#include <QVector>
#include <atomic>
#include <cmath>

struct ElasticCalibration;
struct SpectrumScan;

// Local estimates are learned from spatial references only. A matched measured
// blank is a separate alternative, never added on top of the same diffuse signal.
enum class AirMode { Off, DarkNmf, Blank };
struct AirSettings {
    AirMode mode = AirMode::Off;
    int gap = 3, width = 12, rank = 2;
    double scale = 1.;
    QString blankFile;
    bool enabled() const {
        return mode != AirMode::Off;
    }
    void validate() const;
    QJsonObject metadata() const;
};
struct AirPatch {
    QVector<int> pixels;
    double weight = 0;
};
struct AirEstimate {
    QVector<double> background; // Integrated signal-aperture units after I0 normalization, if enabled
    QVector<AirPatch> patches;
    int components = 0;
    double residual = NAN;
    QString skipped;
    bool applied() const {
        return !background.isEmpty();
    }
    int referenceSize() const;
    QJsonObject diagnostics() const;
};

class AirSampler {
  public:
    // Create once per detector, then consume the same repaired frames as the ROI integrator.
    void prepare(const ElasticCalibration &, bool filtered, int detector, const AirSettings &, int frames,
                 const std::atomic_bool &);
    void collect(int index, const double *pixels, double divisor);
    void finish(SpectrumScan &, const std::atomic_bool &) const;

  private:
    struct Tile {
        QVector<int> pixels;
        QVector<double> curve;
        QPointF center;
        double counts = 0;
    };
    struct Neighborhood {
        int row = 0, area = 0;
        QVector<Tile> tiles;
    };
    static AirEstimate estimate(const Neighborhood &, const SpectrumScan &, const std::atomic_bool &);
    QVector<Neighborhood> m_regions;
};
