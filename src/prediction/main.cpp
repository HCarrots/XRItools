#include "PredictionWindow.h"
#include "UiLanguage.h"
#include "UiTheme.h"

#include <QApplication>
#include <QStatusBar>
#include <QTranslator>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("XRItools"));
    app.setApplicationName(QStringLiteral("XRIPrediction"));
    app.setApplicationVersion(QStringLiteral(XRI_VERSION));
    QTranslator translator;
    const auto configureLanguage = [&](const QString &language) {
        app.removeTranslator(&translator);
        UiLanguage::configure(app, language, translator, QStringLiteral(":/i18n/xri_prediction_en.qm"));
    };
    const auto language = UiLanguage::preference();
    configureLanguage(language);
    UiTheme::configure(app);
    prediction::PredictionWindow window(language);
    QObject::connect(&window, &prediction::PredictionWindow::languageRequested, &window, [&](const QString &selected) {
        configureLanguage(selected);
        window.retranslate();
        if (!UiLanguage::savePreference(selected))
            window.statusBar()->showMessage(QCoreApplication::translate("UiLanguage", "语言已切换，本次设置无法保存。"), 5000);
    });
    window.show();
    return app.exec();
}
