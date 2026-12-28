#pragma once
#include <QByteArray>
#include <QJsonArray>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <array>

enum class RoiState { Pending, Valid, Invalid };
struct CrystalRoi {
    QString label, detector;
    QRect rect; // numpy convention: [x1,x2), [y1,y2)
    RoiState state = RoiState::Pending;
    QVector<QPoint> mask; // Empty for a rectangular ROI.
    QVector<QPoint> pixels() const;
    QPointF center() const;
    bool sharesPixels(const CrystalRoi &other) const;
};
class CrystalRois {
  public:
    static constexpr int ModuleSize = 15;
    CrystalRois();
    const QVector<CrystalRoi> &items() const {
        return m_items;
    }
    bool assign(int row, const QRect &rect, const QSize &detectorSize);
    bool assignMask(int row, const QVector<QPoint> &mask, const QSize &detectorSize);
    bool assignGeometry(int row, const CrystalRoi &roi, const QSize &size, QPoint delta = {}, bool clip = false);
    bool translateModule(int module, QPoint delta, const QVector<QSize> &sizes, bool clip, QString &error);
    static QVector<QPoint> decodeMask(const QJsonArray &runs, const QSize &detectorSize);
    void invalidate(int row);
    void clear(int row);
    int count(RoiState state) const;
    static QByteArray convertTextFiles(const QStringList &files, const QVector<QSize> &sizes,
                                       QStringList *notes = nullptr);
    static std::array<QByteArray, 2> exportTextTables(const QByteArray &json,
                                                    QStringList *approximatedMasks = nullptr);
    QByteArray serialize(const QString &source, const QVector<QSize> &sizes) const;
    bool restore(const QByteArray &json, const QVector<QSize> &sizes, QString *error);

  private:
    QVector<CrystalRoi> m_items;
};
