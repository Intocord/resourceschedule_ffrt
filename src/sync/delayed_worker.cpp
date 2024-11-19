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
#include "dfx/trace/ffrt_trace.h"
#include "util/name_manager.h"
namespace ffrt {
DelayedWorker::DelayedWorker() : futex(0)
{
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
            struct timespec ts;
            struct timespec *p = &ts;
            // FFRT_TRACE_BEGIN("delay HandleWork");
            // FFRT_LOGE("delay HandleWork");
            HandleWork(&p);
            // FFRT_TRACE_END();
            lock.unlock();
            // int ret = -1;
            // while (ret == -1) {
            //     ret = syscall(SYS_futex, &futex, FUTEX_WAIT_BITSET_PRIVATE, 0, p, 0, -1);
            // }
            // FFRT_TRACE_BEGIN("futex");
            // FFRT_LOGE("futex ret:%d, errono:%d, %s", ret, errno, strerror(errno));
            // FFRT_TRACE_END();
            int ret = syscall(SYS_futex, &futex, FUTEX_WAIT_BITSET_PRIVATE, 0, p, 0, -1);
            FFRT_LOGE("futex ret:%d, errono:%d, %s", ret, errno, strerror(errno));
        }
    });
    t.detach();
}

DelayedWorker::~DelayedWorker()
{
    lock.lock();
    futex = -1;
    lock.unlock();

    while (!exited) {
        syscall(SYS_futex, &futex, FUTEX_WAKE_PRIVATE, 1);
        FFRT_LOGE("futex ~wake");
    }
}

DelayedWorker& DelayedWorker::GetInstance()
{
    static DelayedWorker instance;
    return instance;
}

void DelayedWorker::HandleWork(struct timespec** p)
{
    const int NS_PER_SEC = 1000000000;

    while (!map.empty()) {
        time_point_t now = std::chrono::steady_clock::now();
        auto cur = map.begin();
        // std::chrono::nanoseconds ns_cur = cur->first.time_since_epoch();
        // (*p)->tv_sec = ns_cur.count() / NS_PER_SEC;
        // (*p)->tv_nsec = ns_cur.count() % NS_PER_SEC;
        // std::chrono::nanoseconds ns_now = now.time_since_epoch();
        // auto now_sec = ns_now.count() / NS_PER_SEC;
        // auto now_nsec = ns_now.count() % NS_PER_SEC;
        // FFRT_LOGE("delay ret, p.tv_sec:%ld, p.tv_nsec:%ld, now.tv_sec:%ld, now.tv_nsec:%ld\n",
        //     (*p)->tv_sec, (*p)->tv_nsec, now_sec, now_nsec);
        if (cur->first <= now) {
            DelayedWork w = cur->second;
            // FFRT_LOGE("delay task");
            map.erase(cur);
            lock.unlock();
            (*w.cb)(w.we);
            lock.lock();
            if (futex < 0) {
                return;
            }
        } else {
            std::chrono::nanoseconds ns = cur->first.time_since_epoch();
            (*p)->tv_sec = ns.count() / NS_PER_SEC;
            (*p)->tv_nsec = ns.count() % NS_PER_SEC;
            // FFRT_LOGE("delay ret");
            futex = 0;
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
        FFRT_LOGE("futex wake");
    }

    return true;
}

bool DelayedWorker::remove(const TimePoint& to, WaitEntry* we)
{
    std::lock_guard<decltype(lock)> l(lock);

    auto range = map.equal_range(to);
    for (auto it = range.first; it != range.second; ++it) {
        if (it->second.we == we) {
            map.erase(it);
            return true;
        }
    }

    return false;
}
} // namespace ffrt