#pragma once
#include <QJsonObject>

namespace ArtifactTests {
void catalog();
void cover(const QJsonObject &);
void declared(const QJsonObject &);
void appendManifest(const QString &directory);
void legacyManifest(const QString &directory);
} // namespace ArtifactTests
