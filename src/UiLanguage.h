#pragma once
#include <QString>

class QApplication;
class QTranslator;

namespace UiLanguage {
bool supported(const QString &language);
QString preference();
bool savePreference(const QString &language);
void configure(QApplication &app, const QString &language, QTranslator &translator,
               const QString &englishCatalog = QStringLiteral(":/i18n/xri_en.qm"));
}
