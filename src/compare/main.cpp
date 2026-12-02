#include "ProjectWindow.h"
#include "UiTheme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <cstdio>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("XRICompare"));
    QCoreApplication::setApplicationVersion(QStringLiteral(XRI_VERSION));

    QCommandLineParser parser;
    const QCommandLineOption version(QStringLiteral("version"));
    const QCommandLineOption project(QStringLiteral("project"), QStringLiteral("Open a comparison project"),
                                     QStringLiteral("path"));
    parser.addOption(version);
    parser.addOption(project);
    if (!parser.parse(app.arguments()) || !parser.positionalArguments().isEmpty()
        || (parser.isSet(project) && (parser.values(project).size() != 1 || parser.value(project).isEmpty()))
        || (parser.isSet(version) && parser.isSet(project))) {
        const auto error = parser.errorText().isEmpty() ? QStringLiteral("Expected --project <path> or --version.")
                                                        : parser.errorText();
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 2;
    }
    if (parser.isSet(version)) {
        std::printf("XRICompare %s\n", XRI_VERSION);
        return 0;
    }

    UiTheme::configure(app);
    compare::ProjectWindow window;
    if (parser.isSet(project))
        window.openProject(parser.value(project));
    window.show();
    return app.exec();
}
