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
#ifndef FFRT_API_C_EXECUTOR_TASK_H
#define FFRT_API_C_EXECUTOR_TASK_H

#include <stdint.h>
#include <stdbool.h>
#include <sys/epoll.h>
#include "type_def_ext.h"
#include "c/timer.h"

/**
 * @brief Struct of the executor_task, also aligns with the base task class.
 * See the detail range of "type" in the brief of "ffrt_executor_task_type_t".
 */
typedef struct ffrt_executor_task {
    uintptr_t reserved[2];
    uintptr_t type;
    void* wq[2];
} ffrt_executor_task_t;

/**
 * @brief The executor task types.
 * For the normal task, the io task, the queue task and the xpu task, the value of "type" in the ffrt_executor_task_t
 * struct equals their "ffrt_executor_task_type_t".
 *
 * But for the libuv task, ffrt_uv_task is only used to register the executing function for libuv.
 * The real value of "type" in the "ffrt_executor_task" struct of libuv is a user space address.
 *
 * Also, users can dynamicly implement custom tasks by registering a self-defined function. But the user-defined task
 * types used to register functions are distinct from the pre-defined types.
 *
 * User-defined type range:
 *   ffrt_invalid_task ~ 0x0000FFFF (32-bits ARM and x86)
 *   ffrt_invalid_task ~ 0x0x000000000000FFFF (64-bits ARM and x86)
 * Note: the self-defined type is limited in the null pointer trap of the user space address.
 *
 * Libuv task type range:
 *     0x00010000 ~ 0x0x7FFFFFFF (32-bits ARM and x86)
 *     0x0x00000000000010000 ~ 0x0000FFFFFFFFFFFF (64-bits ARM and x86)
 * Note: the libuv type is limited in the user space address.
 */
typedef enum {
    ffrt_normal_task = 0,
    ffrt_io_task = 1,
    ffrt_uv_task, // only used to register func for libuv
    ffrt_queue_task,
    ffrt_xpu_task,
    ffrt_invalid_task,
} ffrt_executor_task_type_t;

/**
 * @brief Function defined to be executed by the workers. The ffrt_executor_task_func is used by the io task and
 * the uv task, but also can be used to define custom tasks. See the detail usage of registering custom tasks in the
 * brief of "ffrt_executor_task_register_func".
 *
 * @param data Indicates the args of the function defined by users, notes that "data" is the pointer of the task.
 * @param qos Indicates the qos of the task.
 * @version 1.0
 */
typedef void (*ffrt_executor_task_func)(ffrt_executor_task_t* data, ffrt_qos_t qos);

/**
 * @brief Registers a user-defined function for the workers to execute.
 *
 * Steps to define a custom task:
 * 1. Choose a user-defined type, e.g.
 *    "ffrt_executor_task_type_t custom_type = 5;"
 * 2. Define a custom task structure:
 *      "typedef struct custom_task {
 *          ffrt_executor_task_t header_{0, 0, 5};
 *          std::function coreProcess_;
 *          void* args_;
 *      } custom_task_t;"
 * 3. Define a ffrt_executor_task_func, e.g.
 *     "void custom_ffrt_execute_func(ffrt_executor_task_t* data, ffrt_qos_t qos) {
 *          ffrt_qos_t qos;
 *          custom_task_t task = static_cast<custom_task_t>(data);
 *          data->coreProcess_(data->args_);
 *       }"
 * 4. Register the custom task, e.g.
 *      "ffrt_executor_task_register_func(custom_ffrt_execute_func, custom_type);"
 * 5. Submit custom executor task, e.g.
 *      "void func(void* args) {}
 *       custom_task_t task;
 *       int data[2] = {0, 1};
 *       task.coreProcess_ = func;
 *       task.data = data;
 *       ffrt_task_attr_t attr;
 *       attr.qos = ffrt_qos_default;
 *       ffrt_executor_task_submit(&task, &attr);"
 * @param func Indicates a user-defined function.
 * @param type Indicates which task type the function belongs to.
 * @version 1.0
 */
FFRT_C_API void ffrt_executor_task_register_func(ffrt_executor_task_func func, ffrt_executor_task_type_t type);

/**
 * @brief Submit a uv/io/custom task. See the detail usage in the brief of "ffrt_executor_task_register_func".
 *
 * @param task Indicates a pointer to the task.
 * @param attr Indicates a pointer to the task attribute.
 * @version 1.0
 */
FFRT_C_API void ffrt_executor_task_submit(ffrt_executor_task_t* task, const ffrt_task_attr_t* attr);

/**
 * @brief Cancels a uv/io/custom task. If the task is being executed by a worker or has been executed, the function
 * returns 0 and if the task is canceled successfully, returns 1.
 *
 * @param task Indicates a pointer to the task.
 * @param qos Indicates the qos of the task.
 * @return Returns 1 for success or 0 for failed.
 * @version 1.0
 */
FFRT_C_API int ffrt_executor_task_cancel(ffrt_executor_task_t* task, const ffrt_qos_t qos);

/**
 * @brief Wakes up the FFRT poller, which is responsible for performing
 * epoll operations on the FFRT worker based on the provided QoS.
 *
 * @param qos Specifies the QoS level of FFRT worker that runs poller.
 *
 * @version 1.0
 */
FFRT_C_API void ffrt_poller_wakeup(ffrt_qos_t qos);

/**
 * @brief Gets the number of epoll operations performed by FFRT poller under the specified QoS.
 *
 * @param qos Specifies the QoS level of FFRT worker that runs poller.
 *
 * @return The number of epoll operations executed by the poller under the specified QoS.
 * @version 1.0
 */
FFRT_C_API uint8_t ffrt_epoll_get_count(ffrt_qos_t qos);

/**
 * @brief Queries the status of a specified FFRT timer task.
 *
 * @param qos Specifies the QoS level of FFRT worker that runs timer.
 * @param handler The handle that identifies the timer task to query.
 *
 * @return The execution status of the timer task associated with the specified handle.
 * @version 1.0
 */
FFRT_C_API ffrt_timer_query_t ffrt_timer_query(ffrt_qos_t qos, ffrt_timer_t handle);

/**
 * @brief Operates on an epoll instance (as ffrt poller) to add,
        modify, or remove file descriptors for event monitoring.
 * @param qos The QoS level of FFRT worker that runs poller.
 * @param op The epoll operation to be performed. It can be one of the following:
 *            - `EPOLL_CTL_ADD`: Add a new file descriptor to the epoll instance.
 *            - `EPOLL_CTL_MOD`: Modify an existing file descriptor in the epoll instance.
 *            - `EPOLL_CTL_DEL`: Remove a file descriptor from the epoll instance.
 * @param fd The file descriptor to be operated on.
 * @param events The events to be monitored on the specified file descriptor. Common values include:
 *               - `EPOLLIN`: Ready for reading.
 *               - `EPOLLOUT`: Ready for writing.
 *               - `EPOLLERR`: Error condition.
 *               - `EPOLLHUP`: Hang-up condition.
 * @param data A pointer to user-defined data that will be passed as an argument to
        the callback function when the event is triggered.
 * @param cb The callback function that will be invoked when the specified event occurs on the file descriptor.
 *
 * @return 0 on success, or -1 on failure.
 * @version 1.0
 */
FFRT_C_API int ffrt_epoll_ctl(ffrt_qos_t qos, int op, int fd, uint32_t events, void* data, ffrt_poller_cb cb);

/**
 * @brief Waits for epoll events to occur within a FFRT task.
 *
 * @param qos The QoS level of FFRT worker that runs poller.
 * @param events A pointer to an array of `struct epoll_event` where the events triggered by epoll.
 *               will be stored. The array should be large enough to hold at least `max_events` events.
 * @param max_events The maximum number of events to be returned.
 * @param timeout The timeout in milliseconds. The task will block until either:
 *                - An event occurs on the monitored file descriptors, or
 *                - The timeout expires. A value of `-1` means infinite wait, while `0` means non-blocking.
 *
 * @return The number of events triggered (can be less than or equal to `max_events`), or -1 if an error occurs.
 * @version 1.0
 */
FFRT_C_API int ffrt_epoll_wait(ffrt_qos_t qos, struct epoll_event* events, int max_events, int timeout);

/**
 * @brief Gets the time a task has waited in FFRT poller.
 *
 * @param taskHandle A pointer to the task whose wait time will be retrieved.
 *
 * @return The time in seconds that the specified task has waited in the poller.
 *         If the task is not found or there is an error, the return value will be 0.
 * @version 1.0
 */
FFRT_C_API uint64_t ffrt_epoll_get_wait_time(void* taskHandle);

/**
 * @brief Submits a coroutine IO task.
 *
 * @param co Indicates the args of a task executor function.
 * @param exec Indicates a task executor function.
 * @param destroy Indicates the destroy function of a task.
 * @param in_deps Indicates a pointer to the input dependencies.
 * @param out_deps Indicates a pointer to the output dependencies.
 * @param attr Indicates a task attribute.
 * @version 1.0
 */
FFRT_C_API void ffrt_submit_coroutine(void* co, ffrt_coroutine_ptr_t exec, ffrt_function_t destroy,
    const ffrt_deps_t* in_deps, const ffrt_deps_t* out_deps, const ffrt_task_attr_t* attr);

/**
 * @brief Wakeups a Rust IO task. Only used in Rust IO task.
 *
 * @param task Indicates a pointer to the task.
 * @version 1.0
 */
FFRT_C_API void ffrt_wake_coroutine(void* task);

/**
 * @brief Obtains current coroutine stack address and size.
 *
 * @param stack_addr Coroutine stack address.
 * @param size Coroutine stack size.
 * @return Returns <b>0</b> if the stack is obtained;
 *         returns <b>-1</b> otherwise.
 * @since 12
 * @version 1.0
 */
FFRT_C_API bool ffrt_get_current_coroutine_stack(void** stack_addr, size_t* size);

/**
 * @brief Obtains the pointer of the currently executing task on a worker. If called on non-worker threads,
 * returns nullptr.
 *
 * @param none.
 * @return Returns current task.
 * @since 12
 * @version 1.0
 */
FFRT_C_API void* ffrt_get_cur_task(void);

/**
 * @brief Set the "task_local" flag in ffrt_task_attr.
 *
 * @param attr The ffrt_task_attr struct.
 * @param task_local The bool value to be set.
 * @return none.
 * @since 12
 * @version 1.0
 */
FFRT_C_API void ffrt_task_attr_set_local(ffrt_task_attr_t* attr, bool task_local);

/**
 * @brief Obtains the taskLocal flag in ffrt_task_attr.
 *
 * @param attr The ffrt_task_attr struct.
 * @return The bool value of task_local.
 * @since 12
 * @version 1.0
 */
FFRT_C_API bool ffrt_task_attr_get_local(ffrt_task_attr_t* attr);

/**
 * @brief Obtains the thread id of the input task handle. If the task is being executed on a worker, returns the thread
 * id of the worker. If not, return 0.
 *
 * @param task_handle The task pointer.
 * @return The thread id of the input task handle.
 * @version 1.0
 */
FFRT_C_API pthread_t ffrt_task_get_tid(void* task_handle);

/**
 * @brief Obtains the task id cached by the current thread.
 *
 * @return Returns the task id.
 * @version 1.0
 */
FFRT_C_API uint64_t ffrt_get_cur_cached_task_id(void);
#endif