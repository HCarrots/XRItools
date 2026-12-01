#pragma once
#include <QElapsedTimer>
#include <QJsonObject>

namespace Bench {
inline void record(QJsonObject &phases, const QString &name, qint64 ns, qint64 bytes = 0) {
    auto phase = phases[name].toObject();
    phase["wall_ms"] = phase["wall_ms"].toDouble() + double(ns) / 1e6;
    phase["bytes"] = phase["bytes"].toInteger() + bytes;
    phases[name] = phase;
}

class Phase {
  public:
    Phase(QJsonObject *phases, QString name, qint64 bytes = 0)
        : m_phases(phases), m_name(std::move(name)), m_bytes(bytes) {
        if (m_phases)
            m_elapsed.start();
    }
    ~Phase() { finish(); }
    Phase(const Phase &) = delete;
    Phase &operator=(const Phase &) = delete;
    void finish() {
        if (!m_phases)
            return;
        record(*m_phases, m_name, m_elapsed.nsecsElapsed(), m_bytes);
        m_phases = nullptr;
    }
  private:
    QJsonObject *m_phases;
    QString m_name;
    qint64 m_bytes;
    QElapsedTimer m_elapsed;
};
}
