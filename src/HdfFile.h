#pragma once
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <functional>
#include <stdexcept>

struct HdfNode {
    QString name, path, type, shape, link;
    bool group = false, numeric = false, cacheable = false;
    QVector<quint64> dims;
    QVector<QPair<QString, QString>> attributes;
};

struct SliceRequest {
    QString file, path;
    QVector<quint64> indices;
    int xAxis = -1, yAxis = -1;
};

// Detector stacks use dimension zero for time. Both bounds are inclusive.
// A last index of -1 follows the end of the stack, including on a new scan.
struct FrameRange {
    int first = 0, last = -1;
};

struct DataSlice {
    QString path, text, error;
    QVector<double> values;
    QVector<quint64> dims, starts, strides;
    int width = 0, height = 0, xAxis = -1, yAxis = -1;
    quint64 finiteCount = 0;
    double minimum = 0, maximum = 0, mean = 0, sum = 0;
    bool sampled = false;
    quint64 summedFrames = 0;
};

// Each operation owns its HDF5 handles. A process-wide mutex also supports
// HDF5 builds without thread-safety; background reads never share handles.
enum class ScanFormat { Generic, Scan, GridScan };
class QMutex;

class HdfFile {
  public:
    static QMutex &ioMutex();
    static ScanFormat formatFromFileName(const QString &file);
    static void checkReadable(const QString &file);
    static HdfNode inspect(const QString &file, const QString &path);
    static QVector<HdfNode> children(const QString &file, const QString &path);
    static DataSlice read(const SliceRequest &request, const std::atomic_bool *cancel = nullptr);
    // The optional visitor sees the unmodified frame in storage order before accumulation.
    using FrameVisitor = std::function<void(quint64, const double *, int, int)>;
    static DataSlice sumFrames(const QString &file, const QString &path, const std::atomic_bool &cancel,
                               std::atomic<int> *progress = nullptr, FrameRange range = {},
                               bool transpose = false, const FrameVisitor &visitor = {});
    // Unsubsampled detector input for Mask R-CNN. A frame of -1 sums blocks of eight.
    static DataSlice spotImage(const QString &file, const QString &path, int frame);
    static void visitFrames(const QString &file, const QString &path, const std::atomic_bool &cancel,
                            const std::function<void(int, const double *, int, int)> &visitor);
};
