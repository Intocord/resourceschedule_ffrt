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

#include <gtest/gtest.h>
#include <iostream>
#include "util/slab.h"

using namespace std;
using namespace ffrt;
using namespace testing;
using namespace std::chrono;

class DelayedWorkerTest : public testing::Test {
protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }

    virtual void SetUp()
    {
    }

    virtual void TeadDown()
    {
    }
};

int cbCount = 0;
WaitUntilEntry* CreateWaitUntilEntry(uint64_t timeoutMs)
{
    WaitUntilEntry* we = new (SimpleAllocator<WaitUntilEntry>::allocMem()) WaitUntilEntry();
    we->cb = ([&](WaitEntry* we) {
        cout << "delayedWorker cb, count:" << ++cbCount << endl;
    });
    auto now = time_point_cast<microseconds>(steady_clock::now());
    we->tp = time_point_cast<steady_clock::duration>(now + microseconds(timeoutMs));
    return we;
}

/*
 * 测试用例名称：delayed_worker_dispatch_success
 * 测试用例描述：测试DelayedWorker类dispatch方法功能正常
 * 操作步骤：    1、分别提交1个延迟50ms和1个延迟150ms的定时任务
 *              2、判断指定时间回调函数执行成功
 * 预期结果：    DelayedWorker类dispatch方法成功将任务加入到延迟队列中，并在指定的时间后执行回调函数
 */
TEST_F(DelayedWorkerTest， delayed_worker_dispatch_success)
{
    CreateWaitUntilEntry* we1 = CreateWaitUntilEntry(50 * 1000);
    EXPECT_TRUE(DelayedWorker::GetInstance().dispatch(we1->tp, we1, we1->cb));
    CreateWaitUntilEntry* we2 = CreateWaitUntilEntry(150 * 1000);
    EXPECT_TRUE(DelayedWorker::GetInstance().dispatch(we2->tp, we2, we2->cb));
    usleep(100 * 1000);
    EXPECT_EQ(cbCount, 1);
    usleep(100 * 1000);
    EXPECT_EQ(cbCount, 2);
    SimpleAllocator(CreateWaitUntilEntry)::FreeMem(static_cast<WaitUntilEntry*>(we1));
    SimpleAllocator(CreateWaitUntilEntry)::FreeMem(static_cast<WaitUntilEntry*>(we2));
}