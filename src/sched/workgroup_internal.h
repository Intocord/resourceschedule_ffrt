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

#ifndef WORKGROUP_INCLUDE
#define WORKGROUP_INCLUDE

#include <unistd.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <cstdbool>
#include <chrono>
#include <fcntl.h>
#include <string>
#include "task_client_adapter.h"

constexpr int RS_UID = 1003;

constexpr int MAX_WG_THREADS = 32;

#define MAX_FRAME_BUFFER 6
#define gettid() syscall(SYS_gettid)
namespace ffrt {
enum WgType {
    TYPE_DEFAULT = 0,
    TYPE_RS = 1,
    TYPE_MAX
};

struct WorkGroup {
    bool started;
    int rtgId;
    int tids[MAX_WG_THREADS];
    uint64_t interval;
    WgType type;
};

#if defined(QOS_FRAME_RTG)
struct Workgroup* WorkgroupCreate(uint64_t interval);
void WorkgroupStartInterval(struct Workgroup* wg);
void WorkgroupStopInterval(struct Workgroup* wg);
void WorkgroupJoin(struct Workgroup* wg, int tid);
int WorkgroupClear(struct Workgroup* wg);
bool JoinWG(int tid);
#else /* !QOS_FRAME_RTG */

#ifdef QOS_WORKER_FRAME_RTG
WorkGroup* CreateRSWorkGroup(unit64 interval);
bool JoinRSWorkGroup(int tid);
bool LeaveRSWorkGroup(int tid);
bool DestroyRSWorkGroup();
#endif
inline void WorkgroupStartInterval(struct Workgroup* wg)
{
    if (wg->started) {
        return;
    }
    wg->started = true;
}

inline void WorkgroupStopInterval(struct Workgroup* wg)
{
    if (!wg->started) {
        return;
    }
    wg->started = false;
}

inline struct Workgroup* WorkgroupCreate(uint64_t interval __attribute__((unused)))
{
#ifdef QOS_WORKER_FRAME_RTG
    int uid = getuid();
    if(uid == RS_UID) {
      return CreateRSWorkgroup(interval);
    }
#endif
    struct Workgroup* wg = new (std::nothrow) struct Workgroup();
    if (wg == nullptr) {
        return nullptr;
    }
    return wg;
}

inline void WorkgroupJoin(struct Workgroup* wg, int tid)
{
    (void)wg;
    (void)tid;
}

inline int WorkgroupClear(struct Workgroup* wg)
{
#ifdef QOS_WORKER_FRAME_RTG
    int uid = getuid();
    if(uid == RS_UID) {
        return DestroyRSWorkgroup();
    }
#endif
    delete wg;
    wg = nullptr;
    return 0;
}

inline bool JoinWG(int tid)
{
#ifdef QOS_WORKER_FRAME_RTG
    int uid = getuid();
    if(uid == RS_UID) {
        return JoinRSWorkGroup(tid);
    }
#endif
    (void)tid;
    return true;
}
#ifdef QOS_WORKER_FRAME_RTG
inline bool LeaveWG(int tid)
{
    int uid = getuid();
    if(uid == RS_UID) {
       return LeaveRSWorkGroup(tid);
    }
    return true;
}
#endif

#endif /* QOS_FRAME_RTG */
}
#endif
