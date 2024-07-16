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
#ifndef WITH_NO_MOCKER
#include <mockcpp/mockcpp.hpp>
#endif
#include <fcntl.h>
#include "eu/osattr_manager.h"
#ifndef WITH_NO_MOCKER
#include "eu/qos_config.h"
#endif
#include "eu/qos_interface.h"

using namespace ffrt;

class CgroupQosTest : public testing::Test {
protected:
    static void SetUpTestCase()
    {
#ifndef WITH_NO_MOCKER
        MOCKER(write).stubs().will(returnValue(0));
        MOCKER(read).stubs().will(returnValue(0));
#endif
    }

    static void TearDownTestCase()
    {
#ifndef WITH_NO_MOCKER
        GlobalMockObject::verify();
#endif
    }

    virtual void SetUp()
    {
    }

    virtual void TearDown()
    {
    }
};

TEST_F(CgroupQosTest, UpdateSchedAttr_test)
{
        ffrt_os_sched_attr attr = {100, 10, 99, 99, 9, "2-3"};
        int ret = 0;
#ifndef WITH_NO_MOCKER
        ret = OSAttrManager::Instance()->UpdateSchedAttr(QoS(static_cast<int>(qos_defined_ive)), &attr);
        EXPECT_EQ(ret, 0);
#endif
        ret = OSAttrManager::Instance()->UpdateSchedAttr(QoS(static_cast<int>(qos_user_interactive)), &attr);
        EXPECT_EQ(ret, -1);
}

TEST_F(CgroupQosTest, SetTidToCGroup_test)
{
        OSAttrManager::Instance()->SetTidToCGroup(100);
        OSAttrManager::Instance()->SetTidToCGroup(-1);
}

TEST_F(CgroupQosTest, SetCGroupCtlPara_test)
{
        OSAttrManager::Instance()->SetCGroupCtlPara("", 1);
        OSAttrManager::Instance()->SetCGroupCtlPara("test", 1);
}

TEST_F(CgroupQosTest, SetCGroupSetPara_test)
{
        OSAttrManager::Instance()->SetCGroupSetPara("", "1");
        OSAttrManager::Instance()->SetCGroupSetPara("test", "1");
}

TEST_F(CgroupQosTest, SetTidToCGroupPrivate_test)
{
        OSAttrManager::Instance()->SetTidToCGroupPrivate("test", 100);
        OSAttrManager::Instance()->SetTidToCGroupPrivate("test", -1);
}

TEST_F(CgroupQosTest, SetCGroupPara_test)
{
        int a = 100;
        OSAttrManager::Instance()->SetCGroupPara("/proc/cpuinfo", a);
}

TEST_F(CgroupQosTest, SetCGroupPara_err_test)
{
#ifndef WITH_NO_MOCKER
        MOCKER(write).stubs().will(returnValue(0));
        MOCKER(read).stubs().will(returnValue(0));
#endif
        int a = 3;
        OSAttrManager::Instance()->SetCGroupPara("/proc/cpuinfo", a);
#ifndef WITH_NO_MOCKER
        MOCKER(write).stubs().will(returnValue(-1));
        MOCKER(read).stubs().will(returnValue(0));
#endif
        OSAttrManager::Instance()->SetCGroupPara("/proc/cpuinfo", a);
#ifndef WITH_NO_MOCKER
        MOCKER(write).stubs().will(returnValue(0));
        MOCKER(read).stubs().will(returnValue(33));
#endif
        OSAttrManager::Instance()->SetCGroupPara("/proc/cpuinfo", a);
}

class QosTest : public testing::Test {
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

    virtual void TearDown()
    {
    }
};

TEST_F(QosTest, QosConfig_test)
{
#ifndef WITH_NO_MOCKER
        QosConfig::Instance().setPolicySystem();
#endif
}

class QosInterfaceTest : public testing::Test {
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

    virtual void TearDown()
    {
    }
};

TEST_F(QosInterfaceTest, QosPolicyTest)
{
    struct QosPolicyData qp = {0, 0, 0, 0, 0};
    struct QosPolicyDatas policyDatas = {0, 0, {qp}};

    QosPolicy(&policyDatas);
}

TEST_F(QosInterfaceTest, FFRTEnableRtgTest)
{
    bool flag = false;
    FFRTEnableRtg(flag);
}

TEST_F(QosInterfaceTest, FFRTAuthEnableTest)
{
    unsigned int uid = 3039;
    unsigned int uaFlag = 0x1fff;
    unsigned int status = 3;
    FFRTAuthEnable(uid, uaFlag, status);
}

TEST_F(QosInterfaceTest, FFRTAuthSwitchTest)
{
    unsigned int uid = 3039;
    unsigned int rtgFlag = 0x1fff;
    unsigned int qosFlag = 0x0003;
    unsigned int status = 3;
    FFRTAuthSwitch(uid, rtgFlag, qosFlag, status);
}

TEST_F(QosInterfaceTest, FFRTAuthDeleteTest)
{
    unsigned int uid = 3039;
    FFRTAuthDelete(uid);
}

TEST_F(QosInterfaceTest, FFRTAuthPauseTest)
{
    unsigned int uid = 3039;
    unsigned int uaFlag = 0x1fff;
    unsigned int status = 3;
    FFRTAuthEnable(uid, uaFlag, status);
    FFRTAuthPause(uid);
}

TEST_F(QosInterfaceTest, FFRTAuthGetTest)
{
    unsigned int uid = 3039;
    unsigned int uaFlag = 0x1fff;
    unsigned int status = 3;

    FFRTAuthEnable(uid, uaFlag, status);
    FFRTAuthGet(uid, &uaFlag, &status);
}

TEST_F(QosInterfaceTest, FFRTQosApplyTest)
{
    unsigned int level = 1;

    FFRTQosApply(level);
}

TEST_F(QosInterfaceTest, FFRTQosApplyForOtherTest)
{
    unsigned int level = 1;
    int tid = 0;

    FFRTQosApplyForOther(level, tid);
}

TEST_F(QosInterfaceTest, FFRTQosLeaveTest)
{
    FFRTQosLeave();
}

TEST_F(QosInterfaceTest, FFRTQosLeaveForOtherTest)
{
    unsigned int level = 1;
    int tid = 0;
    FFRTQosApplyForOther(level, tid);

    FFRTQosLeaveForOther(tid);
}
