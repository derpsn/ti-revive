// logwriter.h - writes the plug-in's log on a thread of its own (audit 2026-12-22 #7). DeviceOut::log opened, wrote and
// closed diag.log per line on the thread that sends the notes, so a slow disk (a virus scanner, a network home folder)
// held the notes. push() only queues the line under a short lock. Not for the audio thread: it locks and allocates.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace vti {

class LogWriter
{
public:
    using Sink = std::function<void(const std::string &line)>; // on the writer thread, one line at a time, in order
    // max: lines that wait while the disk hangs (a full note probe is 1023 at once); more are dropped and counted
    explicit LogWriter(Sink sink, size_t max = 2048);
    ~LogWriter(); // writes what is queued first
    void push(std::string line); // the whole line with its time stamp and '\n'; any thread
    void flush();                // returns when every line pushed before is written

private:
    void run();
    const Sink sink_;
    const size_t max_;
    std::mutex mu_; // never held while the sink runs
    std::condition_variable work_, done_;
    std::deque<std::string> queue_;
    uint64_t pushed_ = 0, written_ = 0; // lines taken into the queue / through the sink
    int lost_ = 0;                      // dropped since the writer last took the queue, so they belong right after it
    bool stop_ = false;
    std::thread thread_; // last: it uses everything above
};

// appends each line to `path`, which becomes path.1 when it is over `limit` bytes (cc/diag.h rotate_log). Opened per
// line: whole lines when several instances and processes write one file, and a crash loses only what is queued
LogWriter::Sink log_file_sink(const std::string &path, unsigned long long limit);

} // namespace vti
