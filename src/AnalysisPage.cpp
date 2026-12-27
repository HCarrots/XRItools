#include "AnalysisPage.h"
#include <QDialog>
#include <QStackedLayout>

AnalysisPage::AnalysisPage(QWidget *parent)
    : QWidget(parent), m_stack(new QStackedLayout(this)), m_steps(new QWidget) {
    m_stack->setContentsMargins(0, 0, 0, 0);
    m_stack->addWidget(m_steps);
}

QDialog *AnalysisPage::currentDetail() const {
    return m_detail;
}

void AnalysisPage::returnToSteps() {
    if (auto *panel = currentDetail())
        panel->reject();
}

void AnalysisPage::showDetail(QDialog *panel, bool reusable) {
    showPanel(panel, m_stack, reusable);
}

void AnalysisPage::showPanel(QDialog *panel, QStackedLayout *area, bool reusable) {
    if (currentDetail() == panel)
        return;
    returnToSteps();
    if (area->indexOf(panel) < 0) {
        panel->setParent(area->parentWidget(), Qt::Widget);
        panel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        area->addWidget(panel);
        connect(panel, &QWidget::windowTitleChanged, this, [this, panel] {
            if (currentDetail() == panel)
                emit detailChanged();
        });
        connect(panel, &QDialog::finished, this, [this, panel, area, reusable] {
            if (currentDetail() == panel) {
                m_detail = nullptr;
                area->setCurrentIndex(0);
                emit detailChanged();
            }
            if (!reusable) {
                area->removeWidget(panel);
                panel->deleteLater();
            }
        });
    }
    m_detail = panel;
    area->setCurrentWidget(panel);
    emit detailChanged();
}
