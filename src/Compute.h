#pragma once
#include "ImagingIO.h"
#include <QCoreApplication>
#include <algorithm>
#pragma push_macro("emit")
#undef emit
#include <tbb/blocked_range.h>
#include <tbb/global_control.h>
#include <tbb/info.h>
#include <tbb/parallel_for.h>
#include <tbb/parallel_pipeline.h>
#include <tbb/task_arena.h>
#include <tbb/task_group.h>
#pragma pop_macro("emit")

namespace Compute {
// Own output blocks exclusively. Keep reductions in their original order, and choose grain and
// pipeline capacity from the input dimensions, independently of arena size.
class Run {
  public:
    Run(const QJsonObject &runtime, const std::atomic_bool &stop)
        : m_requested(runtime["threads"].toInteger()), m_hardware(std::max(1, tbb::info::default_concurrency())),
          m_threads(m_requested ? int(std::min<qint64>(m_hardware, m_requested)) : std::max(1, m_hardware - 1)),
          m_stop(stop), m_limit(tbb::global_control::max_allowed_parallelism, m_threads), m_arena(m_threads),
          m_context(tbb::task_group_context::isolated), m_previous(current) {
        current = this;
    }
    ~Run() { current = m_previous; }
    Run(const Run &) = delete;
    Run &operator=(const Run &) = delete;
    int threads() const { return m_threads; }
    QString warning() const {
        if (m_requested <= m_hardware)
            return {};
        return QCoreApplication::translate("Compute", "请求 %1 个计算线程，已限制为 %2。")
            .arg(m_requested).arg(m_threads);
    }
    bool canceled() {
        if (!m_stop.load(std::memory_order_relaxed))
            return false;
        m_context.cancel_group_execution();
        return true;
    }
    template <class F> void execute(F &&work) {
        if (!canceled())
            m_arena.execute([&] { work(m_context); });
        check();
    }
    void check() {
        canceled();
        ImageUtil::cancel(m_stop);
    }
    inline static thread_local Run *current = nullptr;
  private:
    qint64 m_requested;
    int m_hardware, m_threads;
    const std::atomic_bool &m_stop;
    tbb::global_control m_limit;
    tbb::task_arena m_arena;
    tbb::task_group_context m_context;
    Run *m_previous;
};

template <class F> void forBlocks(qsizetype size, const F &work) {
    auto *run = Run::current;
    if (!run || size < 2 || run->threads() == 1) {
        for (qsizetype i = 0; i < size; ++i) {
            if (run && run->canceled())
                break;
            work(i);
        }
        if (run)
            run->check();
        return;
    }
    run->execute([&](tbb::task_group_context &context) {
        tbb::parallel_for(tbb::blocked_range<qsizetype>(0, size, 1), [&](const auto &range) {
            if (run->canceled())
                return;
            for (auto i = range.begin(); i < range.end(); ++i)
                work(i);
        }, context);
    });
}
}
