/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
 * Description: Declarations of DynamicGpuTask.
 * Create: 2024-01-11
 */
#ifndef FFRT_QOS_REGISTER_IMPL_H
#define FFRT_QOS_REGISTER_IMPL_H
#include <cstdint>
#include <mutex>
namespace ffrt {
constexpr int MAX_REGISTER_QOS_NUM = 8;
constexpr int MAX_BIND_COMBINATION = 6;
class QosRegister {
public:
    QosRegister();
    ~QosRegister() = default;
    static inline QosRegister* Instance()
    {
        static QosRegister ins;
        return &ins;
    }
    int Register(int expectQos, int bindCores, int priority);
    unsigned long GetAffinity(int customQos);
    int GetPriority(int customQos);
    int GetExpectQos(int customQos);

private:
    struct QosAttr {
        int expectQos;
        int bindCores;
        int priority;
    };
    QosAttr qosTable_[MAX_REGISTER_QOS_NUM];
    uint8_t count_ = 0;
    std::mutex mutex_;
    unsigned long GetAffinityByBindCores(int bindCores);
};
}
#endif