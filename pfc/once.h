#pragma once

#include <functional>
#include <atomic>
#include "lockless.h"


namespace pfc {


    //! Minimalist class to call some function only once. \n
    //! Presumes low probability of concurrent run() calls actually happening, \n
    //! but frequent calls once already initialized, hence only using a single acquire load of the done flag. \n
    //! If using a modern compiler you might want to use std::call_once instead. \n
    //! The called function is not expected to throw exceptions.
    struct once_flag_lite {
        std::atomic<bool> guard = false;
        std::atomic<bool> done = false;

        once_flag_lite() = default;
        void operator=(once_flag_lite const&) = delete;
        once_flag_lite(once_flag_lite const&) = delete;
    };

    //! Out-of-line part of call_once(), runs only until initialization has completed.
    void call_once_slow( once_flag_lite &, std::function<void () > );

    //! Fast path is inline: a single acquire load and branch, no std::function constructed once initialized.
    template<typename F> inline void call_once( once_flag_lite & flag, F && work ) {
        if ( flag.done.load(std::memory_order_acquire) ) return;
        call_once_slow( flag, std::forward<F>(work) );
    }

    class runOnceLock {
    public:
        template<typename F> void run(F && f) {call_once(m_flag, std::forward<F>(f));}
        runOnceLock() = default;
        runOnceLock(runOnceLock const&) = delete;
        void operator=(runOnceLock const&) = delete;
    private:
        once_flag_lite m_flag;
    };
}
