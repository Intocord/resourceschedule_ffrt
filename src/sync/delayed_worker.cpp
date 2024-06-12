/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "delayed_worker.h"

#include <unistd.h>
#include <sys/syscall.h>
#include <sys/prctl.h>
#include <thread>
#include <linux/futex.h>
#include "dfx/log/ffrt_log_api.h"
#include "util/name_manager.h"
#include "../dfx/trace/ffrt_trace.h"
#include "tm/cpu_task.h"
namespace ffrt {
DelayedWorker::DelayedWorker() : futex(0)
{
    // FFRT_TRACE_BEGIN("delay DelayedWorker");
    FFRT_LOGE("delay DelayedWorker");
    // FFRT_TRACE_END();
    std::thread t([this]() {
    struct sched_param param;
    param.sched_priority = 1;
    int ret = pthread_setschedparam(pthread_self(), SCHED_RR, &param);
    if (ret != 0) {
        FFRT_LOGE("[%d] set priority failed ret[%d] errno[%d]\n", pthread_self(), ret, errno);
    }
        prctl(PR_SET_NAME, DELAYED_WORKER_NAME);
        for (;;) {
            lock.lock();
            if (futex < 0) {
                lock.unlock();
                exited = true;
                break;
            }
            struct timespec64 ts;
            struct timespec64 *p = &ts;
            // FFRT_TRACE_BEGIN("delay HandleWork");
            FFRT_LOGE("delay HandleWork");
            HandleWork(&p);
            // FFRT_TRACE_END();
            lock.unlock();
            syscall(SYS_futex, &futex, FUTEX_WAIT_BITSET_PRIVATE, 0, p, 0, CLOCK_MONOTONIC);
        }
    });
    t.detach();
}

DelayedWorker::~DelayedWorker()
{
    // FFRT_TRACE_BEGIN("delay ~DelayedWorker");
    FFRT_LOGE("delay ~DelayedWorker");
    // FFRT_TRACE_END();
    lock.lock();
    futex = -1;
    lock.unlock();

    while (!exited) {
        // FFRT_TRACE_BEGIN("delay ~DelayedWorker destruct");
        FFRT_LOGE("delay ~DelayedWorker destruct");
        syscall(SYS_futex, &futex, FUTEX_WAKE_PRIVATE, 1);
        // FFRT_TRACE_END();
    }
}

void DelayedWorker::HandleWork(struct timespec64** p)
{
    const int NS_PER_SEC = 1000000000;

    while (!map.empty()) {
        time_point_t now = std::chrono::steady_clock::now();
        auto cur = map.begin();
        std::chrono::nanoseconds ns_cur = cur->first.time_since_epoch();
        (*p)->tv_sec = ns_cur.count() / NS_PER_SEC;
        (*p)->tv_nsec = ns_cur.count() % NS_PER_SEC;
        std::chrono::nanoseconds ns_now = now.time_since_epoch();
        FFRT_LOGE("delay while, p.tv_sec:%lld, p.tv_nsec:%lld, now.tv_sec:%lld, now.tv_nsec:%lld", 
                (*p)->tv_sec, (*p)->tv_nsec, ns_now.count() / NS_PER_SEC, ns_now.count() % NS_PER_SEC);
        if (cur->first <= now) {
            DelayedWork w = cur->second;
            // FFRT_TRACE_BEGIN(("delay task|" + std::to_string(w.we->task->gid) + "|name|" + w.we->task->label + "|futex|" + std::to_string(futex.load())).c_str());
            // FFRT_LOGE("delay task:%u, name:%s, futex:%d", w.we->task->gid, w.we->task->label.c_str(), futex.load());
            FFRT_LOGE("delay task");
            map.erase(cur);
            lock.unlock();
            (*w.cb)(w.we);
            // FFRT_TRACE_END();
            lock.lock();
            if (futex < 0) {
                return;
            }
        } else {
            std::chrono::nanoseconds ns = cur->first.time_since_epoch();
            (*p)->tv_sec = ns.count() / NS_PER_SEC;
            (*p)->tv_nsec = ns.count() % NS_PER_SEC;
            DelayedWork w = cur->second;
            std::chrono::nanoseconds ns_now = now.time_since_epoch();
            // FFRT_TRACE_BEGIN(("delay ret|" + std::to_string(w.we->task->gid) + "|name|" + w.we->task->label + "|futex|" + std::to_string(futex.load())).c_str());
            // FFRT_LOGE("delay ret, p.tv_sec:%ld, p.tv_nsec:%ld, now.tv_sec:%ld, now.tv_nsec:%ld", 
                // (*p)->tv_sec, (*p)->tv_nsec, ns_now.count() / NS_PER_SEC, ns_now.count() % NS_PER_SEC);
            int a = 0x1234;
            char *b = (char*)&a;
            FFRT_LOGE("b:%x", *b);
            FFRT_LOGE("delay ret");
            futex = 0;
            // FFRT_TRACE_END();
            return;
        }
    }

    *p = nullptr;
    futex = 0;
}

bool DelayedWorker::dispatch(const time_point_t& to, WaitEntry* we, const std::function<void(WaitEntry*)>& wakeup)
{
    bool w = false;
    std::lock_guard<decltype(lock)> l(lock);

    if (futex < 0) {
        return false;
    }

    time_point_t now = std::chrono::steady_clock::now();
    if (to <= now) {
        return false;
    }

    if (map.empty() || to < map.begin()->first) {
        w = true;
    }
    map.emplace(to, DelayedWork {we, &wakeup});
    if (w) {
        futex = 1;
        syscall(SYS_futex, &futex, FUTEX_WAKE_PRIVATE, 1);
    }

    return true;
}
} // namespace ffrt