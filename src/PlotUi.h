#pragma once

#include "Save.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QMenu>
#include <QMessageBox>
#include <QRubberBand>
#include <QStandardPaths>
#include <optional>
#include <stdexcept>
#include <utility>

namespace PlotUi {

class ZoomBox {
  public:
    bool active() const { return m_origin.has_value(); }

    void begin(QWidget *plot, const QPointF &origin) {
        if (!m_band)
            m_band = new QRubberBand(QRubberBand::Rectangle, plot);
        m_origin = origin;
        m_band->setGeometry(QRect(origin.toPoint(), QSize(0, 0)));
        m_band->show();
    }

    void move(const QPointF &end, const QRectF &bounds) {
        m_band->setGeometry(box(end, bounds).toAlignedRect());
    }

    QRectF finish(const QPointF &end, const QRectF &bounds) {
        const auto selected = box(end, bounds);
        cancel();
        return selected.width() >= 5. && selected.height() >= 5. ? selected : QRectF{};
    }

    void cancel() {
        if (m_band)
            m_band->hide();
        m_origin.reset();
    }

  private:
    QRectF box(const QPointF &end, const QRectF &bounds) const {
        return QRectF(*m_origin, end).normalized().intersected(bounds);
    }

    QRubberBand *m_band = nullptr;
    std::optional<QPointF> m_origin;
};

inline QRectF zoomView(const QRectF &view, const QRectF &selected, const QRectF &bounds, bool yUp) {
    const double x = (selected.left() - bounds.left()) / bounds.width();
    const double y = (yUp ? bounds.bottom() - selected.bottom() : selected.top() - bounds.top()) / bounds.height();
    return {view.x() + x * view.width(), view.y() + y * view.height(), selected.width() / bounds.width() * view.width(),
            selected.height() / bounds.height() * view.height()};
}

inline QAction *addSaveImageAction(QMenu &menu, QWidget *plot, const QString &suggestion,
                                   std::function<QImage()> image) {
    const auto title = QCoreApplication::translate("PlotUi", "保存图片");
    auto *action = menu.addAction(title + QStringLiteral("…"), plot, [plot, title, suggestion, image = std::move(image)] {
        const auto file = SavePaths::manualFile(plot, title, QCoreApplication::translate("PlotUi", "PNG 图像 (*.png)"),
                                               QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
                                                   .filePath(suggestion),
                                               QStringLiteral("png"));
        if (file.isEmpty())
            return;
        if (QFileInfo(file).suffix().compare(QStringLiteral("png"), Qt::CaseInsensitive) != 0) {
            QMessageBox::warning(plot, title, QCoreApplication::translate("PlotUi", "图片文件名须以 .png 结尾。"));
            return;
        }
        try {
            const auto rendered = image();
            FileCommit::replaceFile(file, [&](QIODevice &device) {
                if (!rendered.save(&device, "PNG"))
                    throw std::runtime_error("PNG encoding failed");
            });
        } catch (const std::exception &) {
            QMessageBox::critical(plot, title, QCoreApplication::translate("PlotUi", "无法保存图片到 %1。").arg(file));
        }
    });
    action->setObjectName("SavePlotImage");
    return action;
}

} // namespace PlotUi
