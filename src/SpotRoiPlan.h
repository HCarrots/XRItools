#pragma once
#include "CrystalRoi.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <array>

// A scan has one crystal assignment. Detector-local spot numbers are only
// presentation hints and may be reused or renumbered on the next inference.
class SpotRoiPlan {
    Q_DECLARE_TR_FUNCTIONS(SpotRoiPlan)
  public:
    struct Detection {
        QJsonObject report;
        QVector<int> ids;
        QVector<QPointF> centers;
        QVector<QVector<QPoint>> masks;
    };
    struct Progress {
        std::array<int, 2> confirmed{};
        int valid = 0;
        int pending = 0;
        int conflict = -1;
        QString issue;
        bool ready() const { return issue.isEmpty(); }
    };
    static constexpr int first(int detector) { return detector == 0 ? 0 : 60; }
    static constexpr int count(int detector) { return detector == 0 ? 60 : 15; }
    static QString name(int detector);
    static int index(const QString &detector);
    static QString scanPath(const QString &file);

    SpotRoiPlan() = default;
    SpotRoiPlan(const QString &source, const QVector<QSize> &sizes);
    const CrystalRois &rois() const { return m_rois; }
    const Detection &detection(int detector) const { return m_detections[detector]; }
    QSize size(int detector) const { return m_sizes.value(detector); }
    bool empty() const;
    bool hasAssignments() const;
    Progress progress() const;
    QVector<int> matches(int detector) const;
    int acceptReport(const QJsonObject &object, QString &error);
    bool assign(int detector, int row, int spot, QString &error);
    bool assignRectangle(int detector, int row, const QRect &bounds);
    void clear(int index);
    void invalidate(int index);
    bool merge(const QVector<QByteArray> &plans, QString &error);

    // Partially assigned rows are valid in a project draft only.
    QJsonObject draft() const;
    bool restoreDraft(const QJsonObject &entry, QString &error);
    QByteArray analysisPlan(QString &error) const;

  private:
    QString m_source;
    QVector<QSize> m_sizes{QSize(0, 0), QSize(0, 0)};
    CrystalRois m_rois;
    std::array<Detection, 2> m_detections;
};
