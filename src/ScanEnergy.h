#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <optional>

namespace ScanEnergy {
// Mark the frame at the END of a suspect step. Indices always refer to
// acquisition order, including on descending scans.
enum class Mark : unsigned char { Normal, Repeat, Jump, Reversal, Invalid };
struct Report {
    QVector<Mark> marks;
    int repeats = 0, jumps = 0, reversals = 0, invalid = 0;
    double typicalStepEv = 0.;
    bool empty() const { return repeats + jumps + reversals + invalid == 0; }
    QString summary(bool symbols = false) const;
    QJsonObject metadata() const;
};
Report inspect(const QVector<double> &kev);
QString label(Mark mark);
QString warningText(const QJsonArray &records, bool details = false);
void validate(const QVector<double> &kev);

// Interpolation only. Never permute the stored frame, I0 or detector arrays.
class Grid {
  public:
    explicit Grid(const QVector<double> &kev);
    // Keep original frame indices for mean(), even on a reversed or repeated axis.
    static std::optional<Grid> afterFirst(const QVector<double> &kev);
    const QVector<double> &energies() const { return m_kev; }
    QVector<double> mean(const QVector<double> &intensity) const;

  private:
    QVector<double> m_kev;
    QVector<int> m_order, m_ends;
    int m_offset = 0;
};
} // namespace ScanEnergy
