#pragma once

#include "ArtifactCatalog.h"
#include <QStringView>
#include <QVector>

namespace ArtifactCatalog {
bool validPattern(std::string_view pattern);
bool validRelativePath(QStringView path);
const Artifact *matchPath(QStringView phase, QStringView relativePath);
const Artifact *matchResultPath(QStringView phase, QStringView relativePath, bool explicitBundleOutput = false);
QVector<const Artifact *> byScope(Scope);
const char *name(Scope);
const char *name(Format);
const char *name(Manifest);
const char *name(Overwrite);
} // namespace ArtifactCatalog
