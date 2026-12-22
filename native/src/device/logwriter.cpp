#include "logwriter.h"
#include "cc/diag.h"
#include "model/utf8.h"
#include <cstdio>
#include <ctime>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <pthread.h>
#else
#include <sys/resource.h>
#endif

namespace vti {

// the log never competes with the notes; best effort
static void lower_priority()
{
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#elif defined(__APPLE__)
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#else
    setpriority(PRIO_PROCESS, 0, 10); // on Linux this is the calling thread alone, not the DAW
#endif
}

LogWriter::LogWriter(Sink sink, size_t max) : sink_(std::move(sink)), max_(max), thread_([this] { run(); }) {}

LogWriter::~LogWriter()
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        stop_ = true;
    }
    work_.notify_one();
    thread_.join();
}

void LogWriter::push(std::string line)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (queue_.size() >= max_) {
            lost_++;
            return;
        }
        queue_.push_back(std::move(line));
        pushed_++;
    }
    work_.notify_one();
}

void LogWriter::flush()
{
    std::unique_lock<std::mutex> lk(mu_);
    const uint64_t until = pushed_;
    done_.wait(lk, [&] { return written_ >= until; });
}

void LogWriter::run()
{
    lower_priority();
    std::deque<std::string> batch;
    std::unique_lock<std::mutex> lk(mu_);
    for (;;) {
        work_.wait(lk, [this] { return stop_ || !queue_.empty(); });
        if (queue_.empty()) // stop_, and everything is written
            return;
        batch.swap(queue_);
        const int lost = lost_;
        lost_ = 0;
        lk.unlock();
        for (const auto &line : batch)
            sink_(line);
        if (lost)
            sink_(std::to_string((long long)std::time(nullptr)) + " Virus TI native: " + std::to_string(lost) +
                  " log line(s) lost, the disk was too slow\n");
        const size_t n = batch.size();
        batch.clear(); // before the lock: push() must not wait for the frees
        lk.lock();
        written_ += n;
        done_.notify_all();
    }
}

LogWriter::Sink log_file_sink(const std::string &path, unsigned long long limit)
{
    return [path, limit](const std::string &line) {
        // the instances of one process share the file: two that both saw it over the limit would rotate twice, and the
        // second time the fresh short file replaces the full .1. Only writer threads wait here
        static std::mutex file_mu;
        std::lock_guard<std::mutex> lk(file_mu);
        cc::rotate_log(path, limit);
        if (FILE *f = u8fopen(path, "a")) {
            fwrite(line.data(), 1, line.size(), f);
            fclose(f);
        }
    };
}

} // namespace vti
