#include "WorkspacePaths.h"
#include <QDir>
#include <QFileInfo>

QString WorkspacePaths::root() { return SavePaths::root(); }
void WorkspacePaths::setRoot(const QString &path) { SavePaths::setRoot(path); }
QString WorkspacePaths::directory(Workflow workflow, Kind kind) { return SavePaths::directory(workflow, kind); }
QString WorkspacePaths::fileToken(QString text, qsizetype maxLength) { return SavePaths::token(text, maxLength); }

QString WorkspacePaths::newPath(Workflow workflow, Kind kind, const QString &source, const QString &name) {
    const QFileInfo file(name);
    const auto relative = SavePaths::uniqueFile(workflow, kind, QFileInfo(source.trimmed()).completeBaseName(),
                                                file.baseName(), file.completeSuffix());
    return relative.isEmpty() ? QString{} : QDir(SavePaths::outputRoot()).filePath(relative);
}

QString WorkspacePaths::saveFile(QWidget *parent, Workflow workflow, Kind kind, const QString &source,
                                 const QString &title, const QString &name, const QString &filter,
                                 const QString &manualSuggestion) {
    return kind == Kind::Config ? SavePaths::saveConfigDialog(parent, workflow, source, title, name, filter,
                                                            manualSuggestion)
                                : SavePaths::saveResultPath(parent, workflow, source, title, name, filter,
                                                           manualSuggestion);
}
