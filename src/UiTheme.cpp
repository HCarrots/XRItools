#include "UiTheme.h"
#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QLabel>
#include <QMessageBox>
#include <QStyle>
#include <QVariant>

namespace {
using UiTheme::Tone;

QString toneName(Tone tone) {
    switch (tone) {
    case Tone::Ready: return QStringLiteral("ready");
    case Tone::Stop:
    case Tone::Error: return QStringLiteral("stop");
    case Tone::Warning: return QStringLiteral("warning");
    case Tone::Active: return QStringLiteral("active");
    case Tone::Neutral: return {};
    }
    return {};
}

class WidgetTheme : public QObject {
  public:
    using QObject::QObject;

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() == QEvent::Polish) {
            if (auto *button = qobject_cast<QAbstractButton *>(object)) {
                const auto label = button->text().simplified();
                if (label != button->text())
                    button->setText(label);
            }
        } else if (event->type() == QEvent::Show) {
            if (auto *box = qobject_cast<QMessageBox *>(object)) {
                const auto icon = box->icon();
                const auto tone = icon == QMessageBox::Critical ? Tone::Error
                                  : icon == QMessageBox::Warning || icon == QMessageBox::Question
                                      ? Tone::Warning : Tone::Neutral;
                UiTheme::setTone(box, tone);
                if (tone == Tone::Warning)
                    for (auto *button : box->buttons())
                        if (box->buttonRole(button) == QMessageBox::YesRole ||
                            box->buttonRole(button) == QMessageBox::DestructiveRole)
                            UiTheme::setTone(button, tone);
            }
        }
        return false;
    }
};
} // namespace

void UiTheme::configure(QApplication &app) {
    for (const auto *file : {"NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "SourceHanSansCN-Regular.otf",
                             "SourceHanSansCN-Bold.otf"}) {
        if (QFontDatabase::addApplicationFont(QStringLiteral(":/assets/fonts/") + QLatin1String(file)) < 0)
            qWarning("Could not load bundled font: %s", file);
    }
    const auto han = QStringLiteral("Source Han Sans CN");
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Han, han);
#endif
    auto defaultFont = app.font();
    defaultFont.setFamilies({QStringLiteral("Noto Sans"), han});
    app.setFont(defaultFont);

    auto palette = app.palette();
    for (auto group : {QPalette::Active, QPalette::Inactive}) {
        palette.setColor(group, QPalette::Highlight, QColor("#175aa9"));
        palette.setColor(group, QPalette::HighlightedText, Qt::white);
    }
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#656f79"));
    app.setPalette(palette);

    QFile stylesheet(QStringLiteral(":/assets/xri-theme.qss"));
    if (stylesheet.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
    app.installEventFilter(new WidgetTheme(&app));
}

void UiTheme::setTone(QWidget *widget, Tone tone) {
    const auto name = toneName(tone);
    if (widget->property("xriTone").toString() == name)
        return;
    widget->setProperty("xriTone", name.isEmpty() ? QVariant{} : QVariant{name});
    if (widget->testAttribute(Qt::WA_WState_Polished)) {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    }
}

void UiTheme::setStatus(QLabel *label, const QString &text, Tone tone) {
    auto description = text;
    if (!text.isEmpty() && tone == Tone::Warning)
        description = QCoreApplication::translate("UiTheme", "警告 · %1").arg(text);
    else if (!text.isEmpty() && tone == Tone::Error)
        description = QCoreApplication::translate("UiTheme", "报错 · %1").arg(text);
    label->setText(description);
    setTone(label, tone);
}
