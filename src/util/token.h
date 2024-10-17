#include <atomic>
#include <cstdio>
#include <stdlib.h>
#include <new>

namespace ffrt{

class Token {
public:
    using token_value_t = std::atomic<unsigned int>;

    Token() = delete;
    Token(unsigned int init) {
        count.store(init);
    }

    inline bool try_acquire()
    {
        bool ret = true;
        for(;;) {
            unsigned int v = count.load(std::memory_order_relaxed);
            if (v == 0) {
                ret = false;
                break;
            }
            if (count.compare_exchange_strong(v, v - 1, std::memory_order_acquire, std::memory_order_relaxed)) {
                break;
            }
        }
        return true;
    }

    inline void release() 
    {
        count.fetch_add(1);
    }

    unsigned int load() 
    {
        return count.load();
    }
private:
    token_value_t count;
};
}