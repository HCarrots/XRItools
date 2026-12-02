#pragma once
#include <QFont>
#include <QGuiApplication>

class QApplication;
class QLabel;
class QWidget;

namespace UiTheme {
enum class Tone { Neutral, Ready, Stop, Error, Warning, Active };

void configure(QApplication &app);
void setTone(QWidget *widget, Tone tone);
void setStatus(QLabel *label, const QString &text, Tone tone = Tone::Neutral);

inline QFont font(int pointSize) {
    auto result = QGuiApplication::font();
    result.setPointSize(pointSize);
    return result;
}
} // namespace UiTheme
