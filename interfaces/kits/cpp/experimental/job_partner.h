/*
 * Copyright (c) 2021-2022 Huawei Device Co., Ltd.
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
#ifndef FFRT_JOB_PARTNER_H
#define FFRT_JOB_PARTNER_H

#include <cstdint>
#include <climits>
#include <functional>
#include <string>
#include <atomic>
#include <condition_variable>
#include <sys/syscall.h>
#include <linux/futex.h>
#include <unistd.h>

#include "ffrt.h"

// todo 想个方法替代掉宏
#define X_TRACE_SCOPE_C(c, fmt, ...)
#define X_TRACE_INT_C(c, name, value)
#define X_CHECK(c, ...)

namespace ffrt {
static constexpr uint64_t cacheline_size = 128;

// todo 想个办法让用户设置
struct default_option {
    // worker
    static inline const uint64_t worker_concurrency_max = 2;
    static constexpr uint64_t worker_thresholds[] = {1000, 2000, 3000, 4000, 40, 50, 60, 70};
    static constexpr int worker_qos = 5; // 0(low)~5(high) // [opt] switch ffrt 优先级，5会上大核
    static constexpr uint64_t worker_retry_us = 100; // worker retry times after job queue is empty
    static constexpr uint64_t worker_queue_depth = 32768; // queue depth shared all worker
    // wait
    static constexpr bool attach_wait = true; // attach to job queue when wait
    static constexpr uint64_t spin_wait_us = 500;
};

// ****** scheduler fine-tune debug info option ******
static constexpr bool debug_trace_n_task = false; // job number in queue based systrace, default not enable
static constexpr bool debug_trace_sched = true; // scheduler action based systrace, default not enable
static constexpr bool debug_trace_job = true; // job run info based systrace, default not enable

// extent for developer
static inline void logd(const char* fmt, ...) {}
static inline void loge(const char* fmt, ...) {}

static inline void pause()
{
#if defined(__x86_64__)
    asm volatile("pause");
#elif defined(__aarch64__)
    asm volatile("isb sy");
#elif defined(__arm__)
    asm volatile("yield");
#endif
}

static void inline barrier_dmb()
{
#if (defined __aarch64__ || defined __arm__)
    asm volatile("dmb 3\n" : : : "memory");
#endif
}

static inline void wfe()
{
#if (defined __aarch64__ || defined __arm__)
    __asm__ volatile("wfe" : : : "memory");
#endif
}

static inline constexpr uint64_t align2n(uint64_t x)
{
    uint64_t i = 1;
    uint64_t t = x;
    while (x >>= 1) {
        i <<= 1;
    }
    return (i < t) ? (i << 1) : i;
}

struct futex {
    static inline void wait(int* uaddr, int val) {
        logd("futex wait in %p", uaddr);
        int r = _futex(uaddr, FUTEX_WAIT_PRIVATE, val, nullptr, 0);
        logd("futex wait %p ret %d", uaddr, r);
    }
    static inline void wake(int* uaddr, int num) {
        int r = _futex(uaddr, FUTEX_WAKE_PRIVATE, num, nullptr, 0);
        logd("futex wake %p ret %d", uaddr, r);
    }

private:
    static inline int _futex(int* uaddr, int op, int val, const struct timespec* timeout, int bitset) {
        return syscall(SYS_futex, uaddr, op, val, timeout, NULL, bitset);
    }
};

struct atomic_wait : std::atomic<int> {
    using std::atomic<int>::atomic;
    using std::atomic<int>::operator=;
    inline void wait(int val) {
        futex::wait((int*)this, val);
    }
    inline auto notify_one() {
        futex::wake((int*)this, 1);
    }
    inline void notify_all() {
        futex::wake((int*)this, INT_MAX);
    }
};

static inline bool& is_main()
{
    static thread_local bool tls_is_main; // todo 自动识别
    return tls_is_main;
}

template<typename T>
static inline void barrier(T& cond_true)
{
    if (!cond_true) {
        X_TRACE_SCOPE_C(debug_trace_sched, "barrier");
        while (!cond_true) {
            pause();
        }
        return;
    }
}

template <class T>
struct ref_obj {
    struct ptr {
        ptr() {}
        ptr(void* p) : p((T*)p) {}
        ~ptr() {
            reset();
        }

        inline ptr(ptr const& h) {
            *this = h;
        }
        inline ptr& operator=(ptr const& h) {
            if (this != &h) {
                p = h.p;
                if (p) {
                    p->inc_ref();
                }
            }
            return *this;
        }

        inline ptr(ptr&& h) {
            *this = std::move(h);
        }
        inline ptr& operator=(ptr&& h) {
            if (this != &h) {
                if (p) {
                    p->dec_ref();
                }
                p = h.p;
                h.p = nullptr;
            }
            return *this;
        }
        constexpr inline T* get() {
            return p;
        }
        constexpr inline const T* get() const {
            return p;
        }
        constexpr inline T* operator -> () {
            return p;
        }
        constexpr inline const T* operator -> () const {
            return p;
        }
        inline operator void* () const {
            return p;
        }
        inline void reset() {
            if (p) {
                p->dec_ref();
                p = nullptr;
            }
        }
    private:
        T* p = nullptr;
    };

    template<class... Args>
    static inline ptr make(Args&& ... args) {
        auto p = new T(std::forward<Args>(args)...);
        logd("%s new %p", __PRETTY_FUNCTION__, p);
        return ptr(p);
    }

    static ptr& singleton() {
        static ptr s = make();
        return s;
    }

    static ptr& thread_singleton() {
        static thread_local ptr s = make();
        return s;
    }

    inline void inc_ref() {
        ref.fetch_add(1, std::memory_order_relaxed);
    }
    inline void dec_ref() {
        if (ref.fetch_sub(1, std::memory_order_relaxed) == 1) {
            logd("%s delete %p", __PRETTY_FUNCTION__, this);
            delete (T*)this;
        }
    }
private:
    std::atomic_uint64_t ref{1};
};

template <typename T>
struct mpmc_queue {
    mpmc_queue(uint64_t cap) : capacity(align2n(cap)), mask(capacity - 1) {
        if (std::is_pod_v<Item>) {
            q = (Item*)malloc(sizeof(Item) * capacity);
        } else {
            q = new Item [capacity];
        }
        for (size_t i = 0; i < capacity; ++i) {
            q[i].iwrite_exp.store(i, std::memory_order_relaxed);
            q[i].iread_exp.store(-1, std::memory_order_relaxed);
        }

        iwrite_.store(0, std::memory_order_relaxed);
        iread_.store(0, std::memory_order_relaxed);
    }

    ~mpmc_queue() {
        if (std::is_pod_v<Item>) {
            free(q);
        } else {
            delete [] q;
        }
    }
    inline uint64_t size() const {
        auto head = iread_.load(std::memory_order_relaxed);
        return iwrite_.load(std::memory_order_relaxed) - head;
    }

    inline bool try_push(const T& data) {
        Item* i;
        auto iwrite = iwrite_.load(std::memory_order_relaxed);
        for (;;) {
            i = &q[iwrite & mask];
            if (i->iwrite_exp.load(std::memory_order_relaxed) != iwrite) { // is full
                return false;
            }
            if ((iwrite_.compare_exchange_weak(iwrite, iwrite + 1, std::memory_order_relaxed))) {
                break;
            }
        }
        i->data = data;
        i->iread_exp.store(iwrite, std::memory_order_release);
        return true;
    }

    inline bool try_pop(T& result) {
        Item* i;
        auto iread = iread_.load(std::memory_order_relaxed);
        for (;;) {
            i = &q[iread & mask];
            if (i->iread_exp.load(std::memory_order_relaxed) != iread) { // is empty
                return false;
            }
            if (iread_.compare_exchange_weak(iread, iread + 1, std::memory_order_relaxed)) {
                break;
            }
        }
        result = i->data;
        i->iwrite_exp.store(iread + capacity, std::memory_order_release);
        return true;
    }
private:
    uint64_t capacity;
    uint64_t mask;
    struct Item {
        T data;
        std::atomic<uint64_t> iwrite_exp; // expect write index after read
        std::atomic<uint64_t> iread_exp; // expect read index after write
    };

    alignas(cacheline_size) Item* q;
    alignas(cacheline_size) std::atomic<uint64_t> iwrite_; // global write index
    alignas(cacheline_size) std::atomic<uint64_t> iread_; // global read index
};

using func_ptr = void(*)(void*);
struct ptr_task {
    func_ptr f;
    void* arg;
};

template<template<class> class Queue>
struct runnable_queue : Queue<ptr_task> {
    runnable_queue(uint64_t depth, const char* name) : Queue<ptr_task>(depth), name(name) {}

    inline void drain() {
        while (try_run());
    }

    inline bool try_run() {
        ptr_task job;
        auto suc = this->try_pop(job);

        if (!suc) {
            return false;
        }

        X_TRACE_INT_C(debug_trace_n_task, name.c_str(), this->size());
        job.f(job.arg);
        return true;
    }

    inline void push(func_ptr f, void* p) {
        uint64_t us = 1;
        while (!this->try_push({f, p})) {
            std::this_thread::sleep_for(std::chrono::microseconds(us));
            us = us << 1;
        }
        X_TRACE_INT_C(debug_trace_n_task, name.c_str(), this->size());
    }

    const std::string name;
};

struct clock {
    using stamp = std::chrono::time_point<std::chrono::high_resolution_clock>;

    static inline stamp now() {
        return std::chrono::high_resolution_clock::now();
    }

    static inline uint64_t ns(const stamp& from, stamp to = now()) {
        return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(to - from).count());
    }
};

template <class FiberLocal = char, class ThreadLocal = char>
struct fiber {
    struct thread_env {
        fiber* cur = nullptr;
        const std::function<bool(fiber*)>* cond = nullptr;
        ThreadLocal tl;
    };

    // 当前上下文
    static thread_env& env() {
        static thread_local thread_env ctx;
        return ctx;
    }

    // 当前上下文的job
    static inline fiber*& cur() {
        return env().cur;
    }

    // 创建协程
    static inline fiber* init(std::function<void()>&& f, void* stack, size_t stack_size) {
        if (stack == nullptr || stack_size < sizeof(fiber) + min_stack_size) {
            return nullptr;
        }
        auto c = new (stack) fiber(std::forward<std::function<void()>>(f), stack_size);
        if (ffrt_fiber_init(&c->fb, (void(*)(void*))fiber_entry, c, (char*)stack + sizeof(fiber),
                stack_size - sizeof(fiber))) {
            c->~fiber<FiberLocal, ThreadLocal>();
            return nullptr;
        }

        logd("job %lu create", c->id);
        return c;
    }

    // 销毁协程
    inline void destroy() {
        X_CHECK(done);
        logd("job %lu destroy", id);
        this->~fiber<FiberLocal, ThreadLocal>();
    }

    // 将this协程切入到当前线程执行，在调度器上下文调用
    // 返回：本次切入会被切出时刻任务是否被done，常用于判断协程是否可以释放
    // 注意: 返回值与直接调用is_done的区别在于，is_done获得的是最新状态
    // 如果pending函数将任务再次调度，则两个值会不同
    inline bool start() {
        bool done;
        auto& e = fiber::env();
        X_TRACE_SCOPE_C(debug_trace_job, "job%lu", id);

        do {
            e.cond = nullptr;
            X_CHECK(e.job == nullptr); // 集中式调度，不支持嵌套
            e.cur = this;
            logd("job %lu switch in", id);
            ffrt_fiber_switch(&link, &fb);
            logd("job %lu switch out", id);
            // pending执行之后task可能已经开始执行，task状态可能被改变，因此缓存本次切出状态
            done = this->done;
        } while (e.cond && !(*e.cond)(this));
        e.cond = nullptr;
        return done;
    }

    // 将当前上下文的协程切出，在协程运行上下文调用
    // pending是切出之后执行的函数，用于解决某些暂态问题
    // 比如：切出之后将协程交给其他线程执行，如果不使用pending会出现两个线程同时执行一个协程的致命错误
    // 如果将协程交给其他线程执行的操作放在pending函数中执行，便不会产生上述错误
    // pending执行时，如果返回为false，会将当前协程再次在本线程上切回执行
    // 因此，pending还可用于反悔机制
    template<bool is_final = false>
    static inline void suspend(const std::function<bool(fiber*)>& cond = nullptr) {
        auto& e = fiber::env();
        auto j = e.cur;
        X_CHECK(j != nullptr);
        if constexpr(is_final) {
            j->done = true; // set flag
        } else {
            e.cond = cond ? &cond : nullptr;
        }
        e.cur = nullptr;

        ffrt_fiber_switch(&j->fb, &j->link);
    }

    FiberLocal& local() {
        return local_;
    }

    uint64_t id;
private:
    static constexpr uint64_t min_stack_size = 32;

    fiber(std::function<void()>&& f, size_t stack_size) {
        fn = std::forward<std::function<void()>>(f);
        id = idx.fetch_add(1, std::memory_order_relaxed);
    }

    static void fiber_entry(fiber* c) {
        c->fn();
        c->fn = nullptr; // release closure
        suspend<true>();
    }

    ffrt_fiber_t fb;
    ffrt_fiber_t link;
    std::function<void()> fn;
    bool done = false;
    FiberLocal local_;
    static inline std::atomic_uint64_t idx{0};
};

struct job_executor : ref_obj<job_executor> {
    inline int init() {
        submit([] {});
        return 0;
    }

    inline void submit(std::function<void()>&& job) {
        auto p = new std::function<void()>(std::forward<std::function<void()>>(job));
        logd("independent_job_submit: %p", p);
        _submit_fast(independent_job_func, p);
    }

    inline void submit_fast(func_ptr f, void* p) {
        logd("independent_job_submit: %p", p);
        _submit_fast(f, p);
    }

    template<bool attach_wait = default_option::attach_wait, uint64_t spin_wait_us = default_option::spin_wait_us>
    inline void wait_cond(const std::function<bool()>& cond_true,
        const std::function<void()>& wait_func = nullptr) {
        // stage1: drain queue
        wait_stat = 1;
        if constexpr(attach_wait) {
            X_TRACE_SCOPE_C(debug_trace_sched, "attach_wait");
            work_q1.drain();
        }
        // stage2: busy wait. job queue is empty, but still some job is doing
        wait_stat = 2;
        if constexpr(attach_wait || spin_wait_us > 0) {
            X_TRACE_SCOPE_C(debug_trace_sched, "busy_wait");
            auto st = clock::now();
            while (attach_wait || clock::ns(st) < spin_wait_us * 1000) {
                if (wait_func) {
                    wait_func();
                }
                if (cond_true()) {
                    wait_stat = 0;
                    return;
                }
                pause();
            }
        }

        // stage3: slow wait.
        wait_stat = 3;
        X_TRACE_SCOPE_C(debug_trace_sched, "slow_wait");
        std::unique_lock<std::mutex> lock(main_wait_mtx);
        main_wait_cv.wait(lock, cond_true);
        wait_stat = 0;
    }

    template<bool attach_wait = default_option::attach_wait, uint64_t spin_wait_us = default_option::spin_wait_us>
    inline void wait(const std::function<void()>& wait_func = nullptr) {
        wait_cond<attach_wait, spin_wait_us>([this] {
            auto aw = alive_w.load(std::memory_order_relaxed);
            return (uint32_t)aw == 0; // low 32 bit means job done
        }, wait_func);
    }

    // steal and run job on caller
    inline bool steal_job() {
        return work_q1.try_run();
    }

    // call inner frame
    inline void _submit_fast(func_ptr f, void* p) {
        X_CHECK(is_main(), "must call submit on main thread");

        auto aw = alive_w.load(std::memory_order_relaxed);
        auto aw_fix = aw >> 32;
        work_q1.push(f, p);
        auto njob_t = work_q1.size();
        if (aw_fix < concurrency_max && (njob_t >= thresholds[aw_fix])) {
            job_executor_worker();
        }
    }

    inline void job_executor_worker() {
        alive_w.fetch_add(((1UL << 32) + 1UL),
            std::memory_order_relaxed); // place here for better performance than place in loop
        ffrt::submit(std::bind(&job_executor::loop, this), {}, {}, task_attr().qos(qos));
    }
private:
    inline static void independent_job_func(void* p_) {
        auto p = (std::function<void()>*)p_;
        X_TRACE_SCOPE_C(debug_trace_job, "sj");
        (*p)();
        logd("independent_job_done%p", p);
        delete p;
    }

    void loop() {
uplevel:
        while (true) {
            auto ret = work_q1.try_run();
            if (!ret) { // queue null
                auto aw = alive_w.fetch_sub(1, std::memory_order_relaxed); // sub 1 do job worker

                // notify
                if (/*!Opt::attach_wait && todo*/wait_stat > 2 && ((uint32_t)aw == 1)) {
                    main_wait_cv.notify_one();
                }
                // retry some times for last worker
                if ((aw >> 32) == 1) {
                    for (uint64_t i = 0; i < retry_us; i++) {
                        if (work_q1.size() > 0) {
                            alive_w.fetch_add(1, std::memory_order_relaxed); // add 1 do job worker
                            goto uplevel;
                        }
                        std::this_thread::sleep_for(std::chrono::microseconds(1));
                    }
                }
                // destroy worker
                alive_w.fetch_sub(1UL << 32, std::memory_order_relaxed); // sub 1 alive worker
                return;
            }
        }
    }

    std::atomic_uint64_t alive_w{ 0 }; // 32 ~63bit alive worker; 0~31bit do job worker

    runnable_queue<mpmc_queue> work_q1{ default_option::worker_queue_depth, "work_que1" }; // high priority, maybe no deps jobs, more deps job can start after this jobs done
    runnable_queue<mpmc_queue> work_q2{ default_option::worker_queue_depth, "work_que2" }; // low priority, maybe deps jobs

    std::condition_variable main_wait_cv;
    std::mutex main_wait_mtx;
    uint64_t wait_stat{ 0 }; // 0:not wait, 1:in wait, 2:queue is null but not all done

    int qos = default_option::worker_qos; // todo construct init
    uint64_t concurrency_max = default_option::worker_concurrency_max;
    const uint64_t* thresholds = default_option::worker_thresholds;
    uint64_t retry_us = default_option::worker_retry_us;
};
using executor_ptr = job_executor::ptr;

struct job_partner : ref_obj<job_partner> {

    /**
    * @brief Set current thread as job_partner master.
    *
    * @since 20
    */
    inline void this_thread_as_master() {
        job_t::env().tl.token = this;
    }

    /**
    * @brief Judge current thread is job_partner master or not.
    *
    * @return Returns <b>ture</b> is job_partner master;
            returns <b>false</b> is not job_partner master.
    * @since 20
    */
    inline bool this_thread_is_master() {
        return job_t::env().tl.token == this;
    }

    /**
    * @brief Submit a job, Can be called on both master and non master threads. If the queue is full, it will retry.
    *
    * @param job Indicates a job executor function closure.
    * @param stack Indicates the job's address.
    * @param stack_size Indicates the job's size.
    * @return Returns <b>1</b> submit fail;
            returns <b>0</b> submit success.
    * @since 20
    */
    inline int submit(std::function<void()>&& job, void* stack, size_t stack_size) {
        auto p = job_t::init(std::forward<std::function<void()>>(job), stack, stack_size);
        if (p == nullptr) {
            loge("job initialize failed, maybe invalid stack_size");
            return 1;
        }
        logd("submit %lu", p->id);
        p->local().partner = this;
        _submit(run_worker_job, p);
        return 0;
    }

    /**
    * @brief Submit a job to master thread, Pause the current task after submitting the closure until the 
            master thread finishes executing the closure and resumes the task. If this interface is called 
            inside a non job, the closure will be executed directly, and if the queue is full, it will retry.
    *
    * @param job Indicates a job executor function closure.
    * @since 20
    */
    static inline void submit_to_master(std::function<void()>&& job) {
        auto p = job_t::cur();
        if (p == nullptr) {
            return job();
        }
        p->local().partner->_submit_to_master(p, std::forward<std::function<void()>>(job));
    }

    /**
    * @brief Waits until all submitted tasks are complete. Can be called only on master but not non master threads.
    * @param help_worker Indicates if be true, current thread will consume the worker_q, else not.
    * @param spin_wait_us Indicates if the worker_q is empty, the current thread will wait for "spin_wait_us" time. 
            If in this time, a job be submitted, the current thread will consume, else will sleep.
    * @return Returns <b>1</b> Non master thread call will wait fail and return 1;
            returns <b>0</b> wait success.
    * @since 20
    */
    template<bool help_worker = true, uint64_t spin_wait_us = default_option::spin_wait_us>
    inline int wait() {
        if (!this_thread_is_master()) {
            return 1;
        }
        X_TRACE_SCOPE_C(debug_trace_sched, "wait on main");
        logd("wait on main");

        for (;;) {
_begin_consume_main_job:
            // 获得最新的写指针位置
            int idx = 1;
            while (main_q.try_run()) {
                if (((idx++ & 0xF) == 0) && worker_num.load(std::memory_order_relaxed) == 0) {
                    job_partner_worker();
                }
            }

            constexpr int policy = 1;
            if constexpr(policy == 0) {
                auto concurrency = job_num.load();
                if (concurrency == 1) { // consume worker job
                    if (worker_q.try_run()) {
                        goto _begin_consume_main_job;
                    }
                } else if (worker_q.size() > worker_num.load() * worker_scale) {
                    job_partner_worker();
                } else if (concurrency == 0) {
                    break;
                }
            } else if constexpr(policy == 1) {
                auto concurrency = job_num.load();
                auto wn = worker_num.load();
                if (wn < worker_max && worker_q.size() > wn * worker_scale) {
                    job_partner_worker();
                }
                //__X_TRACE_SCOPE_C(debug_trace_job, "sjob");
                if (help_worker && worker_q.try_run()) {
                    goto _begin_consume_main_job;
                }
                if (concurrency == 0) {
                    auto st = clock::now();
                    while (clock::ns(st) < spin_wait_us * 1000) {
                        if (main_q.try_run()) {
                            goto _begin_consume_main_job;
                        }
                        if (help_worker && worker_q.try_run()) {
                            goto _begin_consume_main_job;
                        }
                        main_wait.wait(0);
                        main_wait = 0;
                        break;
                    }
                    break;
                }
            }
        }

        logd("wait on main success");
        return 0;
    }

private:
    friend ref_obj<job_partner>;
    struct flocal {
        std::function<void()> main_f;
        job_partner* partner;
    };
    struct tlocal {
        void* token = nullptr;
    };
    using job_t = fiber<flocal, tlocal>;

    job_partner(int worker_qos = ffrt_qos_user_initiated, uint64_t worker_scale = default_worker_scale,
        uint64_t worker_max = default_worker_max, uint64_t worker_delay_us = default_worker_delay_us,
        uint64_t q_depth = default_q_depth) :
        worker_qos(worker_qos), worker_scale(worker_scale), worker_max(worker_max),
        worker_delay_us(worker_delay_us), worker_q(q_depth, "worker_q"), main_q(q_depth, "main_q") {}

    inline void _submit(func_ptr f, void* p) {
        auto concurrency = job_num.fetch_add(1) + 1;
        X_TRACE_INT_C(debug_trace_n_task, "concurrency", concurrency);
        worker_q.push(f, p);

        if (worker_num.load(std::memory_order_relaxed) == 0) {
            job_partner_worker();
        }
    }

    inline void _submit_to_master(job_t* p, std::function<void()>&& job,
        const std::function<bool()>& wait_func = nullptr) {
        logd("submit_and_wait job %lu", (p ? p->id : -1UL));
        p->local().main_f = std::forward<std::function<void()>>(job);
        p->suspend([this](job_t * p) {
            main_q.push(run_main_func, p);
            notify_main();
            return true;
        });
    }

    inline void notify_main() {
        if (main_wait.exchange(1) == 0) {
            main_wait.notify_one();
        }
    }

    inline void job_partner_worker() {
        auto workern = worker_num.fetch_add(1) + 1;
        X_TRACE_INT_C(debug_trace_n_task, "workern", workern);
        X_TRACE_SCOPE_C(debug_trace_sched, "increase worker");
        ffrt::submit([this] {
            auto wn = worker_num.load();
            if (wn < worker_max && worker_q.size() > wn * worker_scale) {
                job_partner_worker();
            }
_re_run_worker:
            while (worker_q.try_run());
            if (worker_num.load() == 1) { // last worker delay
                X_TRACE_SCOPE_C(debug_trace_sched, "stall");
                auto s = clock::now();
                while (worker_delay_us > 0 && clock::ns(s) < worker_delay_us * 1000) {
                    if (worker_q.try_run()) {
                        goto _re_run_worker;
                    }
                    wfe();
                }
            }
            auto workern = worker_num.fetch_sub(1) - 1;
            X_TRACE_INT_C(debug_trace_n_task, "workern", workern);
            if (worker_q.try_run()) { // 解决暂态，保证任何时刻其他线程如果读到worker_num，那么该任务一定会被取走执行
                auto workern = worker_num.fetch_add(1) + 1;
                X_TRACE_INT_C(debug_trace_n_task, "workern", workern);
                goto _re_run_worker;
            }
        }, {}, {}, task_attr().qos(worker_qos));
    }

    static void run_worker_job(void* p_) {
        auto p = (job_t*)p_;
        logd("run worker job %lu", p->id);
        if (p->start()) { // job done
            auto partner = p->local().partner;
            auto concurrency = partner->job_num.fetch_sub(1, std::memory_order_acquire) - 1;
            X_TRACE_INT_C(debug_trace_n_task, "concurrency", concurrency);
            if (concurrency == 0) {
                partner->notify_main();
            }
            p->destroy();
        }
    }

    static void run_main_func(void* p_) {
        auto p = (job_t*)p_;
        {
            logd("run main job %lu from worker", p->id);
            X_TRACE_SCOPE_C(debug_trace_job, "mjob%lu", p->id); //__
            p->local().main_f();
            p->local().main_f = nullptr;
        }
        p->local().partner->worker_q.push(run_worker_job, p);
    }

    template <bool with_delete>
    static void run_func(void* p_) {
        logd("run_main_async_job");
        auto f = (std::function<void()>*)p_;
        (*f)();
        if constexpr(with_delete) {
            delete f;
        }
    }
    static constexpr uint64_t default_q_depth = 1024;
    static constexpr uint64_t default_worker_scale = 20; // expect worker_num = job_num / worker_scale
    static constexpr uint64_t default_worker_max = 2;
    static constexpr uint64_t default_worker_delay_us = 100;
    int worker_qos;
    uint64_t worker_scale;
    uint64_t worker_max;
    uint64_t worker_delay_us;
    std::atomic_uint64_t job_num{0};
    std::atomic_uint64_t job_block_num{0};
    std::atomic_uint64_t worker_num{0};

    runnable_queue<mpmc_queue> worker_q;
    runnable_queue<mpmc_queue> main_q;
    atomic_wait main_wait = 0; // todo, 要使用的
};
using job_partner_ptr = job_partner::ptr;
}
#endif
