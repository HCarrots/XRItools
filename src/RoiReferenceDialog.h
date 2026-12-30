#pragma once

#include "RoiReference.h"
#include <QDialog>
#include <QImage>
#include <QSet>
#include <array>

class QCheckBox;
class QComboBox;
class QGraphicsScene;
class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;
class SpotMaskView;

class RoiReferencePicker final : public QWidget {
    Q_OBJECT
  public:
    RoiReferencePicker(const QVector<QSize> &sizes, const QString &source, bool allowOff, QWidget *parent);
    const CrystalRois &positions() const {
        return m_positions;
    }
    QString path() const;
    bool loadFile(const QString &path);

  signals:
    void changed();
    void failed(const QString &message);

  private:
    QVector<QSize> m_sizes;
    CrystalRois m_positions;
    QComboBox *m_choice;
    int m_index = 0;
};

class RoiReferenceDialog final : public QDialog {
    Q_OBJECT
  public:
    struct Input {
        CrystalRois current;
        QVector<QSize> sizes;
        QVector<int> rows;
        QVector<int> selectedRows;
        std::array<QImage, 2> images;
        std::array<QVector<RoiReference::Spot>, 2> spots;
        const CrystalRois *manualReference = nullptr;
        bool clip = false;
        QString source, referencePath;
    };
    explicit RoiReferenceDialog(Input input, QWidget *parent);
    QVector<RoiReference::Proposal> checked() const;
    QString referencePath() const;

  private:
    void recompute();
    void updateCount();
    void draw();
    Input m_input;
    QVector<RoiReference::Proposal> m_proposals;
    QSet<int> m_unchecked;
    RoiReferencePicker *m_picker = nullptr;
    QComboBox *m_scope;
    QSpinBox *m_radius;
    QCheckBox *m_estimate, *m_focus;
    QTableWidget *m_table;
    QLabel *m_summary, *m_details;
    QPushButton *m_apply;
    QGraphicsScene *m_scene;
    SpotMaskView *m_view;
    int m_detector = -1;
};
