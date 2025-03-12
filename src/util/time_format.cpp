/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include "time_format.h"
#include <chrono>

namespace {
#if defined(__aarch64__)
const uint64_t tsc_base = ffrt::Arm64CntCt();
const std::chrono::steady_clock::time_point steady_base = std::chrono::steady_clock::now();
const uint64_t freq = ffrt::Arm64CntFrq();
#endif
}
namespace ffrt {
uint64_t ConvertTscToSteadyClockCount(uint64_t cntCt) {
#if defined(__aarch64__)
    const uint64_t delta_tsc = cntCt - tsc_base;
    constexpr int Ratio = 1000 * 1000;

    const uint64_t delta_micro = (delta_tsc * Ratio) / freq;

    return static_cast<uint64_t>(std::chrono::time_point_cast<std::chrono::microseconds>(
        steady_base + std::chrono::microseconds(delta_micro)).time_since_epoch().count());
#else
    return cntCt;
#endif
}
}