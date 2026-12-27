#pragma once
#include "AirImage.h"
#include "HdfFile.h"
#include <QImage>
#include <QJsonObject>
#include <memory>

struct AirImageData {
    QString file;
    FrameRange range;
    AirImage::Parameters parameters;
    DataSlice raw;
    AirImage::Result field;
    QString detector() const;
    static QString methodId(AirImage::Method method);
    int flatFrames() const;
    bool unchanged() const {
        return !field.frames.empty() && flatFrames() == int(field.frames.size());
    }
    int first() const {
        return int(raw.starts.value(0));
    }
    int last() const {
        return first() + int(raw.summedFrames) - 1;
    }
    static std::shared_ptr<AirImageData> read(const QString &, const QString &, FrameRange,
                                              AirImage::Parameters, const std::atomic_bool &,
                                              std::atomic<int> *progress = nullptr);
    QJsonObject metadata() const;
    void save(const QString &directory, const QImage &figure) const;
};
using AirImagePtr = std::shared_ptr<const AirImageData>;
