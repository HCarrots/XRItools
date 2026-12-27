#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>

namespace SpotWorker {
inline QString program() {
    const QDir bin(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
    return bin.filePath("helpers/XRISpot.exe");
#else
    const auto worker = bin.filePath("helpers/XRISpot");
#ifdef Q_OS_LINUX
    if (!QFileInfo::exists(worker))
        return bin.absoluteFilePath("../libexec/xri-tools/XRISpot");
#endif
    return worker;
#endif
}

inline void start(QProcess &process, const QStringList &args) {
#ifdef Q_OS_WIN
    // Share XRI's Qt and HDF5 DLLs without changing the parent or system PATH.
    auto env = QProcessEnvironment::systemEnvironment();
    const auto bin = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    env.insert("PATH", bin + QDir::listSeparator() + env.value("PATH"));
    process.setProcessEnvironment(env);
#endif
    process.start(program(), args);
}
} // namespace SpotWorker
