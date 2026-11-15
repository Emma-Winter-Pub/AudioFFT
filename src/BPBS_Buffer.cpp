#include "BPBS_Buffer.h"
#include <algorithm>
#include <cstring>
#include <chrono>
BPBS_Buffer::BPBS_Buffer(size_t capacity)
    : m_capacity(capacity)
    , m_head(0)
    , m_tail(0)
    , m_count(0)
    , m_eof(false)
    , m_aborted(false)
{
    m_buffer.resize(m_capacity);
}
void BPBS_Buffer::abort() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_aborted = true;
    m_condNotEmpty.notify_all();
    m_condNotFull.notify_all();
}
bool BPBS_Buffer::write(const uint8_t* data, size_t len) {
    size_t bytesWritten = 0;
    const uint8_t* src = data;
    while (bytesWritten < len) {
        std::unique_lock<std::mutex> lock(m_mutex);
        while (true) {
            if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed))) return false;
            if (m_seekRequested) return false;
            if (m_count < m_capacity) break;
            m_condNotFull.wait_for(lock, std::chrono::milliseconds(50));
        }
        if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed)) || m_seekRequested) return false;
        size_t spaceAvailable = m_capacity - m_count;
        size_t chunk = std::min(len - bytesWritten, spaceAvailable);
        size_t contiguousSpace = m_capacity - m_head;
        if (chunk <= contiguousSpace) {
            std::memcpy(&m_buffer[m_head], src, chunk);
            m_head += chunk;
            if (m_head == m_capacity) m_head = 0;
        } else {
            std::memcpy(&m_buffer[m_head], src, contiguousSpace);
            size_t remaining = chunk - contiguousSpace;
            std::memcpy(&m_buffer[0], src + contiguousSpace, remaining);
            m_head = remaining;
        }
        m_count += chunk;
        src += chunk;
        bytesWritten += chunk;
        m_condNotEmpty.notify_one();
    }
    return true;
}
void BPBS_Buffer::setEof() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_eof = true;
    m_condNotEmpty.notify_all();
}
int BPBS_Buffer::read(uint8_t* buf, int len) {
    std::unique_lock<std::mutex> lock(m_mutex);
    while (true) {
        if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed))) return -1;
        if (m_count > 0 || m_eof) break;
        m_condNotEmpty.wait_for(lock, std::chrono::milliseconds(50));
    }
    if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed))) return -1;
    if (m_count == 0 && m_eof) return 0;
    size_t requested = static_cast<size_t>(len);
    size_t toRead = std::min(requested, m_count);
    size_t contiguousData = m_capacity - m_tail;
    if (toRead <= contiguousData) {
        std::memcpy(buf, &m_buffer[m_tail], toRead);
        m_tail += toRead;
        if (m_tail == m_capacity) m_tail = 0;
    } else {
        std::memcpy(buf, &m_buffer[m_tail], contiguousData);
        size_t remaining = toRead - contiguousData;
        std::memcpy(buf + contiguousData, &m_buffer[0], remaining);
        m_tail = remaining;
    }
    m_count -= toRead;
    m_fileReadOffset += toRead;
    m_condNotFull.notify_one();
    return static_cast<int>(toRead);
}
size_t BPBS_Buffer::bytesAvailable() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_count;
}
size_t BPBS_Buffer::capacity() const {return m_capacity;}
void BPBS_Buffer::setGlobalStopFlag(std::atomic<bool>* flag) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_globalStopFlag = flag;
}
void BPBS_Buffer::setFileSize(int64_t size) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_fileSize = size;
}
bool BPBS_Buffer::isAborted() const {
    return m_aborted.load(std::memory_order_relaxed);
}
bool BPBS_Buffer::isEof() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_eof;
}
bool BPBS_Buffer::getSeekRequest(int64_t& outTarget) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_seekRequested) {
        outTarget = m_seekTarget;
        return true;
    }
    return false;
}
void BPBS_Buffer::seekCompleted(int64_t newOffset) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_head = 0;
    m_tail = 0;
    m_count = 0;
    m_eof = false;
    m_fileReadOffset = newOffset;
    m_seekRequested = false;
    m_condNotEmpty.notify_all();
}
int64_t BPBS_Buffer::seekRequest(int64_t offset, int whence) {
    std::unique_lock<std::mutex> lock(m_mutex);
    if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed))) return -1;
    if (whence == 0x10000) {
        return m_fileSize;
    }
    int baseWhence = whence & 0x0F;
    int64_t targetPos = -1;
    if (baseWhence == SEEK_SET) targetPos = offset;
    else if (baseWhence == SEEK_CUR) targetPos = m_fileReadOffset + offset;
    else if (baseWhence == SEEK_END) targetPos = m_fileSize + offset;
    else return -1;
    if (targetPos < 0 || (m_fileSize > 0 && targetPos > m_fileSize)) return -1;
    m_seekRequested = true;
    m_seekTarget = targetPos;
    m_condNotFull.notify_all();
    while (m_seekRequested) {
        if (m_aborted || (m_globalStopFlag && m_globalStopFlag->load(std::memory_order_relaxed))) return -1;
        m_condNotEmpty.wait_for(lock, std::chrono::milliseconds(50));
    }
    return targetPos;
}