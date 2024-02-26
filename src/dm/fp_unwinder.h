/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef FP_UNWINDER_H
#define FP_UNWINDER_H

#include <unistd.h>
#include <cinttypes>

namespace ffrt {
class FpUnwinder {
public:
    FpUnwinder();
    ~FpUnwinder();

    static inline void GetFpPcRegs(void *regs)
    {
#if defined(__aarch64__)
        asm volatile(
        "1:\n"
        "adr x12, 1b\n"
        "stp x12, x29, [%[base], #0]\n"
        : [base] "+r"(regs)
        :
        : "x12", "memory");
#endif
    }

    static inline int32_t Unwind(uintptr_t* out, int32_t sz)
    {
        // out[0] = pc;
        GetFpPcRegs((void*)out);
        int32_t index = 0;
        uintptr_t firstFp = out[1];
        uintptr_t fp = firstFp;
        while ((index < sz - 1) && (fp > firstFp - 32*1024) && (out[index] > 4096)) {
            out[++index] = *reinterpret_cast<uintptr_t*>(fp + sizeof(uintptr_t));
            fp = *reinterpret_cast<uintptr_t*>(fp);
        }
        return index;
    }
};
} // namespace OHOS
#endif
