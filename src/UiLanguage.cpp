#include "UiLanguage.h"
#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

bool UiLanguage::supported(const QString &language) {
    return language == "zh_CN" || language == "en";
}

void UiLanguage::configure(QApplication &app, const QString &language, QTranslator &translator,
                           const QString &englishCatalog) {
    const bool english = language == "en";
    const auto target = english ? QLocale::English : QLocale::Chinese;
    app.setAttribute(Qt::AA_DontUseNativeDialogs, QLocale::system().language() != target);
    const bool loaded = english ? translator.load(englishCatalog)
                                : (translator.load("qtbase_zh_CN", app.applicationDirPath() + "/translations") ||
                                   translator.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)) ||
                                   translator.load(":/i18n/xri_qt_zh_CN.qm"));
    if (loaded)
        app.installTranslator(&translator);
    else
        qWarning("Cannot load the XRI UI catalog for %s.", qPrintable(language));
}
