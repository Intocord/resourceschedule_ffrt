#include <gtest/gtest.h>
#include "ffrt_inner.h"
#include "c/executor_task.h"
#include "tm/scpu_task.h"
#include "dfx/log/ffrt_log_api.h"

using namespace std;
using namespace ffrt;
using namespace testing;

class InheriTest : public testing::Test {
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

TEST_F(InheriTest,executorToCPUEUTask)
{
    ffrt_executor_task_t w;
    w.type = 1;
    auto* cputask = reinterpret_cast<SCPUEUTask*>(&w);
    printf("w.addr:%lx\n", reinterpret_cast<uint64_t>(&w));
    printf("w.type Addr%lx\n", reinterpret_cast<uint64_t>(&(w.type)))


    printf("cputask base Addr %lx\n", reinterpret_cast<uint64_t>(cputask));
    printf("cputask.type TaskBase Addr%lx\n", reinterpret_cast<uint64_t>(&(cputask->type)));
    printf("cputask.rc Taskdeleter Addr %lx\n", reinterpret_cast<uint64_t>(&(cputask->rc)));
    printf("cputask.wue Addr %lx\n", reinterpret_cast<uint64_t>(&(cputask->wue)));

    EXPECT_EQ(w.type, 1);
    EXPECT_EQ(cputask->type, 1);
    EXPECT_EQ(rreinterpret_cast<uint64_t>(&(w.type)), reinterpret_cast<uint64_t>(&(cputask->type)));
}