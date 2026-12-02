#include "UiLanguage.h"
#include <QApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

namespace {
constexpr auto key = "ui/language";

QSettings portableSettings() {
    return QSettings(QDir(QCoreApplication::applicationDirPath())
                         .filePath(QCoreApplication::applicationName() + ".language.ini"),
                     QSettings::IniFormat);
}

QSettings userIniSettings() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(),
                     QCoreApplication::applicationName());
}

QString read(const QSettings &settings) {
    const auto value = settings.value(key).toString();
    return UiLanguage::supported(value) ? value : QString{};
}

bool write(QSettings &settings, const QString &language) {
    if (!settings.isWritable())
        return false;
    settings.setValue(key, language);
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}

bool UiLanguage::supported(const QString &language) {
    return language == "zh_CN" || language == "en";
}

QString UiLanguage::preference() {
    // A fallback may be newer than the native setting that could not be updated.
    for (const auto &value : {read(portableSettings()), read(userIniSettings()), read(QSettings{})})
        if (!value.isEmpty())
            return value;
    return QStringLiteral("zh_CN");
}

bool UiLanguage::savePreference(const QString &language) {
    if (!supported(language))
        return false;
    auto portable = portableSettings();
    if (!read(portable).isEmpty())
        return write(portable, language);

    auto ini = userIniSettings();
    if (read(ini).isEmpty()) {
        QSettings native;
        if (write(native, language))
            return true;
    }
    return write(ini, language) || write(portable, language);
}

void UiLanguage::configure(QApplication &app, const QString &language, QTranslator &translator) {
    const bool english = language == "en";
    const auto target = english ? QLocale::English : QLocale::Chinese;
    app.setAttribute(Qt::AA_DontUseNativeDialogs, QLocale::system().language() != target);
    const bool loaded = english ? translator.load(":/i18n/xri_en.qm")
                                : (translator.load("qtbase_zh_CN", app.applicationDirPath() + "/translations") ||
                                   translator.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)) ||
                                   translator.load(":/i18n/xri_qt_zh_CN.qm"));
    if (loaded)
        app.installTranslator(&translator);
    else
        qWarning("Cannot load the XRI UI catalog for %s.", qPrintable(language));
}
