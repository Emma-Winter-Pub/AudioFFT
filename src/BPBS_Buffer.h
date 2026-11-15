#pragma once
#include <vector>
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <cstddef>
#include <atomic>
class BPBS_Buffer {
public:
    explicit BPBS_Buffer(size_t capacity = 128 * 1024 * 1024);
    ~BPBS_Buffer() = default;
    BPBS_Buffer(const BPBS_Buffer&) = delete;
    BPBS_Buffer& operator=(const BPBS_Buffer&) = delete;
    bool write(const uint8_t* data, size_t len);
    void setEof();
    int read(uint8_t* buf, int len);
    void abort();
    size_t bytesAvailable() const;
    size_t capacity() const;
    void setGlobalStopFlag(std::atomic<bool>* flag);
    void setFileSize(int64_t size);
    int64_t seekRequest(int64_t offset, int whence);
    bool getSeekRequest(int64_t& outTarget);
    void seekCompleted(int64_t newOffset);
    bool isAborted() const;
    bool isEof() const;
private:
    std::vector<uint8_t> m_buffer;
    size_t m_capacity;
    size_t m_head;
    size_t m_tail;
    size_t m_count;
    bool m_eof;
    std::atomic<bool> m_aborted;
    mutable std::mutex m_mutex;
    std::condition_variable m_condNotEmpty;
    std::condition_variable m_condNotFull;
    std::atomic<bool>* m_globalStopFlag = nullptr;
    int64_t m_fileSize = 0;
    int64_t m_fileReadOffset = 0;
    bool m_seekRequested = false;
    int64_t m_seekTarget = 0;
};