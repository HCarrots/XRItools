#include "ProjectWindow.h"
#include "UiLanguage.h"
#include "UiTheme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QTranslator>
#include <cstdio>

namespace {
const auto languageKey = QStringLiteral("ui/language");

QString readLanguage(const QSettings &settings) {
    const auto language = settings.value(languageKey).toString();
    return UiLanguage::supported(language) ? language : QString{};
}

bool writeLanguage(QSettings &settings, const QString &language) {
    if (!settings.isWritable())
        return false;
    settings.setValue(languageKey, language);
    settings.sync();
    return settings.status() == QSettings::NoError;
}
} // namespace

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("XRItools"));
    QCoreApplication::setApplicationName(QStringLiteral("XRICompare"));
    QCoreApplication::setApplicationVersion(QStringLiteral(XRI_VERSION));

    QCommandLineParser parser;
    const QCommandLineOption version(QStringLiteral("version"));
    const QCommandLineOption project(QStringLiteral("project"), QStringLiteral("Open a comparison project"),
                                     QStringLiteral("path"));
    const QCommandLineOption languageOption(QStringLiteral("language"),
        QStringLiteral("Switch the interface language (en or zh_CN)"), QStringLiteral("language"));
    parser.addOption(version);
    parser.addOption(project);
    parser.addOption(languageOption);
    if (!parser.parse(app.arguments()) || !parser.positionalArguments().isEmpty()
        || (parser.isSet(project) && (parser.values(project).size() != 1 || parser.value(project).isEmpty()))
        || (parser.isSet(languageOption) && (parser.values(languageOption).size() != 1 ||
                                             !UiLanguage::supported(parser.value(languageOption))))
        || (parser.isSet(version) && (parser.isSet(project) || parser.isSet(languageOption)))) {
        const auto error = parser.errorText().isEmpty() ? QStringLiteral(
            "Expected [--project <path>] [--language <en|zh_CN>] or --version.")
                                                        : parser.errorText();
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 2;
    }
    if (parser.isSet(version)) {
        std::printf("XRICompare %s\n", XRI_VERSION);
        return 0;
    }

    QSettings portable(QDir(app.applicationDirPath()).filePath("XRICompare.language.ini"), QSettings::IniFormat);
    QSettings user(QSettings::IniFormat, QSettings::UserScope, app.organizationName(), app.applicationName());
    const auto local = readLanguage(portable);
    const auto stored = local.isEmpty() ? readLanguage(user) : local;
    const auto requested = parser.value(languageOption);
    const auto language = requested.isEmpty() ? (stored.isEmpty() ? QStringLiteral("zh_CN") : stored) : requested;
    QTranslator translator;
    UiLanguage::configure(app, language, translator, QStringLiteral(":/i18n/xri_compare_en.qm"));
    const bool languageSaved = requested.isEmpty() || writeLanguage(portable, requested) ||
                               (local.isEmpty() && writeLanguage(user, requested));
    UiTheme::configure(app);
    compare::ProjectWindow window(nullptr, [](const QStringList &arguments) {
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments, QDir::currentPath()))
            return false;
        QCoreApplication::quit();
        return true;
    }, language);
    if (parser.isSet(project))
        window.openProject(parser.value(project));
    window.show();
    if (!languageSaved)
        QMessageBox::warning(&window, QCoreApplication::translate("UiLanguage", "警告"),
                             QCoreApplication::translate("UiLanguage", "语言已切换，本次设置无法保存。"));
    return app.exec();
}
