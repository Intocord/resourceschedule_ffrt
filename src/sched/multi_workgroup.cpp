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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include "workgroup_internal.h"
#include "dfx/log/ffrt_log_api.h"

#ifdef QOS_FRAME_RTG
constexpr int HWC_UID = 3039;
constexpr int ROOT_UID = 0;
constexpr int SYSTEM_UID = 1000;
constexpr int RS_RTG_ID = 10;
#endif

namespace ffrt {
#ifdef QOS_FRAME_RTG
static int wgId = -1;
static int wgCount = 0;
#endif

static std::mutex wgLock;

#ifdef QOS_WORKER_FRAME_RTG
static WorkGroup *rsWorkGroup = nullptr;

void WorkgroupInit(struct WorkGroup* wg, uint64_t interval, int rtgId)
{
    wg->started = false;
    wg->interval = interval;
    wg->rtgId = rtgId;

    for (int i = 0; i < MAX_WG_THREADS; i++) {
        wg->tids[i] = -1;
    }
}

int FindThreadInWorkGroup(WorkGroup *workGroup, int tid)
{
    if (workGroup == nullptr) {
        FFRT_LOGE("[RSWorkGroup] find thread %{public}d in workGroup failed, workGroup is null", tid);
        return -1;
    }
    for (int i = 0;i < MAX_WG_THREADS; i++) {
        if (workGroup->tids[i] == tid) {
            return i;
        }
    }
    return -1;
}

bool InsertThreadInWorkGroup(WorkGroup *workGroup, int tid)
{
    if (workGroup == nullptr) {
        FFRT_LOGE("[RSWorkGroup] join thread %{public}d into workGroup failed, workGroup is null", tid);
        return false;
    }

    for (int i = 0; i < MAX_WG_THREADS; i++) {
        if (workGroup->tids[i] == -1) {
            workGroup->tids[i] = tid;
            return true;
        }
    }
    FFRT_LOGE("[RSWorkGroup] join thread %{public}d into RSWorkGroup failed", tid);
    return false;
}

WorkGroup* CreateRSWorkGroup(uint64_t interval)
{
    IntervalReply rs;
    rs.rtgId = -1;
    rs.tid = -1;
    {
        std::lock_guard<std::mutex> lck(wgLock);
        if (rsWorkGroup == nullptr) {
            CTC_QUERY_INTERVAL(QUERY_RENDER_SERVICE, rs);
            if (rs.rtgId > 0) {
                rsWorkGroup = new (std::nothrow) struct WorkGroup();
                if (rsWorkGroup == nullptr) {
                    FFRT_LOGE("[RSWorkGroup] rsWorkGroup malloc failed!");
                    return nullptr;
                }
                WorkgroupInit(rsWorkGroup, interval, rs.rtgId);
            } else {
                FFRT_LOGE("[RSWorkGroup] CTC_QUERY_INTERVAL error!");
            }
        }
    }
    return rsWorkGroup;
}

bool LeaveRSWorkGroup(int tid)
{
    std::lock_guard<std::mutex> lck(wgLock);
    if (rsWorkGroup == nullptr) {
        FFRT_LOGE("[RSWorkGroup] LeaveRSWorkGroup rsWorkGroup is null ,tid:%{public}d", tid);
        return false;
    }
    int existIndex = FindThreadInWorkGroup(rsWorkGroup, tid);
    if (existIndex != -1) {
        rsWorkGroup->tids[existIndex] = -1;
    }
    return true;
}

bool JoinRSWorkGroup(int tid)
{
    std::lock_guard<std::mutex> lck(wgLock);
    if (rsWorkGroup == nullptr) {
        FFRT_LOGE("[RSWorkGroup] join thread %{public}d into RSWorkGroup failed; Create RSWorkGroup first", tid);
        return false;
    }
    int existIndex = FindThreadInWorkGroup(rsWorkGroup, tid);
    if (existIndex == -1) {
        IntervalReply rs;
        rs.rtgId = -1;
        rs.tid = tid;
        CTC_QUERY_INTERVAL(QUERY_RENDER_SERVICE, rs);
        if (rs.rtgId > 0) {
            (void)InsertThreadInWorkGroup(rsWorkGroup, tid);
        } else {
            FFRT_LOGE("[RSWorkGroup] join thread %{public}d into rtg group failed!", tid);
            return false;
        }
    }
    
    return true;
}

bool DestoryRSWorkGroup()
{
    std::lock_guard<std::mutex> lck(wgLock);
    if (rsWorkGroup != nullptr) {
        delete rsWorkGroup;
        rsWorkGroup = nullptr;
        return true;
    }
    return false;
}
#endif

#ifdef QOS_FRAME_RTG
#ifdef QOS_WORKER_FRAME_RTG
bool LeaveWG(int tid)
{
    return true;
}
#endif

bool JoinWG(int tid)
{
    if (wgId < 0) {
        if (wgCount > 0) {
            FFRT_LOGE("[WorkGroup] interval is unavailable");
        }
        return false;
    }
    int addRet = OHOS::RME::AddThreadToRtg(tid, wgId);
    if (addRet == 0) {
        FFRT_LOGI("[WorkGroup] update thread %d success", tid);
    } else {
        FFRT_LOGE("[WorkGroup] update thread %d failed, return %d", tid, addRet);
    }
    return true;
}

void WorkgroupStartInterval(struct WorkGroup* wg)
{
    if (wg == nullptr) {
        FFRT_LOGE("[WorkGroup] input workgroup is null");
        return;
    }

    if (wg->started) {
        FFRT_LOGW("[WorkGroup] already start");
        return;
    }

    if (OHOS::RME::BeginFrameFreq(wg->rtgId, 0) == 0) {
        wg->started = true;
    } else {
        FFRT_LOGE("[WorkGroup] start rtg(%d) work interval failed", wg->rtgId);
    }
}

void WorkgroupStopInterval(struct WorkGroup* wg)
{
    if (wg == nullptr) {
        FFRT_LOGE("[WorkGroup] input workgroup is null");
        return;
    }

    if (!wg->started) {
        FFRT_LOGW("[WorkGroup] already stop");
        return;
    }

    int ret = OHOS::RME::EndFrameFreq(wg->rtgId);
    if (ret == 0) {
        wg->started = false;
    } else {
        FFRT_LOGE("[WorkGroup] stop rtg(%d) work interval failed", wg->rtgId);
    }
}

static void WorkgroupInit(struct WorkGroup* wg, uint64_t interval, int rtgId)
{
    wg->started = false;
    wg->interval = interval;
    wg->rtgId = rtgId;
    wgId = rtgId;

    for (int i = 0; i < MAX_WG_THREADS; i++) {
        wg->tids[i] = -1;
    }
}

struct WorkGroup* WorkgroupCreate(uint64_t interval)
{
    IntervalReply rs;
    rs.rtgId = -1;
    int rtgId = -1;
    int uid = getuid();
    int num = 0;

    if (uid == SYSTEM_UID || uid == HWC_UID) {
        ConcurrentTaskClient::GetInstance().QueryInterval(QUERY_RENDER_SERVICE, rs);
        rtgId = rs.rtgId;
    } else if (uid == ROOT_UID) {
        rtgId = OHOS::RME::CreateNewRtgGrp(num);
    } else {
        ConcurrentTaskClient::GetInstance().QueryInterval(QUERY_UI, rs);
        rtgId = rs.rtgId;
    }

    if (rtgId < 0) {
        FFRT_LOGE("[WorkGroup] create rtg group %d failed", rtgId);
        return nullptr;
    }
    FFRT_LOGI("[WorkGroup] create rtg group %d success", rtgId);

    WorkGroup* wg = nullptr;
    wg = new struct Workgroup();
    if (wg == nullptr) {
        FFRT_LOGE("[WorkGroup] workgroup malloc failed!");
        return nullptr;
    }
    WorkgroupInit(wg, interval, rtgId);
    {
        std::lock_guard<std::mutex> lck(wgLock);
        wgCount++;
    }
    return wg;
}

void WorkgroupJoin(struct WorkGroup* wg, int tid)
{
    if (wg == nullptr) {
        FFRT_LOGE("[WorkGroup] input workgroup is null");
        return;
    }
    FFRT_LOGI("[WorkGroup] %s uid = %d rtgid = %d", __func__, (int)getuid(), wg->rtgId);
    int addRet = OHOS::RME::AddThreadToRtg(tid, wg->rtgId);
    if (addRet != 0) {
        FFRT_LOGE("[WorkGroup] join fail with %d threads for %d", addRet, tid);
    }
}

int WorkgroupClear(struct WorkGroup* wg)
{
    if (wg == nullptr) {
        FFRT_LOGE("[WorkGroup] input workgroup is null");
        return 0;
    }
    int ret = -1;
    int uid = getuid();
    if (uid != SYSTEM_UID && uid != HWC_UID) {
        ret = OHOS::RME::DestroyRtgGrp(wg->rtgId);
        if (ret != 0) {
            FFRT_LOGE("[WorkGroup] destroy rtg group failed");
        } else {
            {
                std::lock_guard<std::mutex> lck(wgLock);
                wgCount--;
            }
        }
    }
    delete wg;
    wg = nullptr;
    return ret;
}
#endif /* QOS_FRAME_RTG */
}
