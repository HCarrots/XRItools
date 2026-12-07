#pragma once

#include <QDoubleSpinBox>
#include <QApplication>
#include <QDrag>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

namespace compare::ui {
template<class T> T *named(T *object, const char *name) {
    object->setObjectName(QLatin1String(name));
    return object;
}

inline QIcon icon(const QString &name) {
    return QIcon(QStringLiteral(":/assets/lucide/%1.svg").arg(name));
}

inline QToolButton *button(QWidget *parent, const char *id, const QString &text, const QString &symbol = {},
                           bool iconOnly = false) {
    auto *result = named(new QToolButton(parent), id);
    result->setText(text);
    result->setIcon(icon(symbol));
    result->setToolTip(text);
    result->setAccessibleName(text);
    result->setToolButtonStyle(iconOnly ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    result->setFocusPolicy(Qt::StrongFocus);
    return result;
}

class NumberField final : public QDoubleSpinBox {
public:
    explicit NumberField(QWidget *parent) : QDoubleSpinBox(parent) {}

protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->modifiers().testFlag(Qt::ShiftModifier) &&
            (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down)) {
            stepBy(event->key() == Qt::Key_Up ? 10 : -10);
            return;
        }
        QDoubleSpinBox::keyPressEvent(event);
    }
};

inline QDoubleSpinBox *number(QWidget *parent, const char *id, double low = -1e12, double high = 1e12,
                              int decimals = 6) {
    auto *field = named(new NumberField(parent), id);
    field->setDecimals(decimals);
    field->setRange(low, high);
    field->setKeyboardTracking(false);
    field->setSingleStep(.1);
    return field;
}

inline void labelLink(QLabel *label, const QString &text) {
    label->setText(QStringLiteral("<a href=\"activate\">%1</a>").arg(text.toHtmlEscaped()));
}

inline QLabel *link(QWidget *parent, const char *id, const QString &text) {
    auto *label = named(new QLabel(parent), id);
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    label->setFocusPolicy(Qt::StrongFocus);
    labelLink(label, text);
    return label;
}

inline QWidget *disclosure(QVBoxLayout *layout, const char *id, const QString &text,
                           std::function<void(bool)> changed = {}) {
    auto *section = named(new QWidget(layout->parentWidget()), id);
    auto *toggle = link(layout->parentWidget(), id, {});
    toggle->setObjectName(QString::fromLatin1(id) + "Toggle");
    const auto update = [toggle, text](bool open) {
        toggle->setText(QStringLiteral("<a href=\"activate\"><img src=\":/assets/lucide/%1.svg\" width=\"12\" height=\"12\"> %2</a>")
            .arg(open ? "chevron-down" : "chevron-right", text.toHtmlEscaped()));
    };
    update(false);
    toggle->setAccessibleName(text);
    layout->addWidget(toggle);
    layout->addWidget(section);
    section->hide();
    QObject::connect(toggle, &QLabel::linkActivated, section, [section, update, changed] {
        if (!section->isHidden())
            section->hide();
        else
            section->show();
        update(!section->isHidden());
        if (changed)
            changed(!section->isHidden());
    });
    return section;
}

class OrderedList : public QListWidget {
public:
    explicit OrderedList(QWidget *parent) : QListWidget(parent) {
        setSelectionMode(ExtendedSelection);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDragDropMode(InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
    }
    std::function<void(const QStringList &, const QString &, bool)> reorder;
    std::function<void(QListWidgetItem *, Qt::KeyboardModifiers)> select;

protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (select && event->button() == Qt::LeftButton) {
            pressed_ = event->position().toPoint();
            pending_ = true;
            started_ = false;
            modifiers_ = event->modifiers();
            setFocus(Qt::MouseFocusReason);
            event->accept();
            return;
        }
        QListWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        if (pending_ && (event->buttons() & Qt::LeftButton) &&
            (event->position().toPoint() - pressed_).manhattanLength() >= QApplication::startDragDistance()) {
            pending_ = false;
            started_ = true;
            if (auto *item = itemAt(pressed_)) {
                if (!item->isSelected())
                    select(item, Qt::NoModifier);
                startDrag(Qt::MoveAction);
            }
            return;
        }
        if (!pending_)
            QListWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (select && event->button() == Qt::LeftButton && (pending_ || started_)) {
            if (pending_)
                select(itemAt(pressed_), modifiers_);
            pending_ = started_ = false;
            return;
        }
        QListWidget::mouseReleaseEvent(event);
    }

    void startDrag(Qt::DropActions actions) override {
        // QListView::startDrag may erase source rows after an accepted move. The model is
        // already updated by the transaction in dropEvent.
        const auto indexes = selectedItems();
        if (indexes.isEmpty())
            return;
        QDrag drag(this);
        drag.setMimeData(mimeData(indexes));
        drag.exec(actions, Qt::MoveAction);
    }

    void dragEnterEvent(QDragEnterEvent *event) override {
        if (event->source() == this)
            QListWidget::dragEnterEvent(event);
        else
            event->ignore();
    }

    void dragMoveEvent(QDragMoveEvent *event) override {
        if (event->source() == this) {
            QListWidget::dragMoveEvent(event);
            event->setDropAction(Qt::MoveAction);
            event->accept();
        } else {
            event->ignore();
        }
    }

    void dropEvent(QDropEvent *event) override {
        if (event->source() != this || !reorder) {
            event->ignore();
            return;
        }
        QStringList ids;
        for (const auto *item : selectedItems())
            ids.append(item->data(Qt::UserRole).toString());
        const auto point = event->position().toPoint();
        const auto *item = itemAt(point);
        const auto rect = item ? visualItemRect(item) : QRect{};
        const bool after = !item || (viewMode() == IconMode ? point.x() >= rect.center().x() : point.y() >= rect.center().y());
        reorder(ids, item ? item->data(Qt::UserRole).toString() : QString{}, after);
        event->setDropAction(Qt::MoveAction);
        event->accept();
    }

private:
    QPoint pressed_;
    Qt::KeyboardModifiers modifiers_{};
    bool pending_ = false, started_ = false;
};
} // namespace compare::ui
