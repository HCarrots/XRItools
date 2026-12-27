#pragma once
#include <QWidget>

class QDialog;
class QStackedLayout;

// Each sample owns its workflow and any open review. Switching modules hides
// the pair together, without a second top-level window or a nested event loop.
class AnalysisPage : public QWidget {
    Q_OBJECT
  public:
    explicit AnalysisPage(QWidget *parent);
    QDialog *currentDetail() const;
    void returnToSteps();

  signals:
    void detailChanged();

  protected:
    QWidget *steps() const { return m_steps; }
    void showDetail(QDialog *panel, bool reusable = false);
    void showPanel(QDialog *panel, QStackedLayout *area, bool reusable = false);

  private:
    QStackedLayout *m_stack;
    QWidget *m_steps;
    QDialog *m_detail = nullptr;
};
