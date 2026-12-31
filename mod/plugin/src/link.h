// The mod's end of the shared memory. No threads and no waiting: the script loop polls it.
#pragma once
#include <windows.h>
#include "../../../shared/diagnostics.h"
#include "../../../shared/protocol.h"

namespace carlink {

class Link {
public:
    // FALSE: not connected yet (tried again later) or made by another version.
    bool open(const wchar_t* name = MAPPING_NAME) {
        if (m_) return true;
        if (wrongVersion) return false;
        map_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
        if (!map_) return false;
        auto* m = static_cast<Shared*>(MapViewOfFile(map_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
        if (!m) {
            wrongVersion = GetLastError() == ERROR_ACCESS_DENIED;  // smaller than ours: an older CarLink.exe is open
            return close(), false;
        }
        uint32_t none = 0;
        // New memory is all zero. Both sides write the same two values, so it doesn't matter who is first.
        if (m->magic.compare_exchange_strong(none, MAGIC)) m->version.store(VERSION);
        const uint32_t version = m->version.load();
        if (m->magic.load() != MAGIC || (version && version != VERSION)) {
            UnmapViewOfFile(m);
            close();
            wrongVersion = true;
            return false;
        }
        m_ = m;
        m_->modPid.store(GetCurrentProcessId());
        // Commands from before this start are not for this car, and an old half-written state is ours to finish.
        m_->commandTail.store(m_->commandHead.load());
        if (m_->stateSeq.load() & 1) m_->stateSeq.fetch_add(1);
        if (m_->garageSeq.load() & 1) m_->garageSeq.fetch_add(1);
        return true;
    }

    void close() {
        if (m_) {
            m_->modAlive.store(0);
            UnmapViewOfFile(m_);
        }
        if (map_) CloseHandle(map_);
        m_ = nullptr;
        map_ = nullptr;
    }

    // The next command, already range-checked. *status is INVALID for one the mod must not run.
    bool next(Command* out, Status* status) {
        if (!m_) return false;
        const uint32_t tail = m_->commandTail.load(std::memory_order_relaxed), head = m_->commandHead.load(std::memory_order_acquire);
        if (head == tail) return false;
        if (head - tail > QUEUE) {  // a writer that lost count: drop everything rather than run half of it
            menu_trace::write("QUEUE out of sync; discarded %u entries",head-tail);
            m_->commandTail.store(head, std::memory_order_release);
            return false;
        }
        *out = m_->commands[tail % QUEUE];
        m_->commandTail.store(tail + 1, std::memory_order_release);
        *status = valid(*out) ? DONE : INVALID;
        menu_trace::received(*out);
        return true;
    }

    void answer(uint32_t id, Status status) {
        menu_trace::answer(id,status);
        if (!m_) return;
        const uint32_t head = m_->resultHead.load(std::memory_order_relaxed);
        m_->results[head % QUEUE] = {id, status};
        m_->resultHead.store(head + 1, std::memory_order_release);
    }

    void publish(const State& s, uint64_t now) {
        if (!m_) return;
        m_->stateSeq.fetch_add(1, std::memory_order_acq_rel);
        std::atomic_thread_fence(std::memory_order_release);
        m_->state = s;
        m_->stateSeq.fetch_add(1, std::memory_order_release);
        m_->modAlive.store(now, std::memory_order_release);
    }

    void publishGarage(const Garage& g) {
        if (!m_) return;
        m_->garageSeq.fetch_add(1, std::memory_order_acq_rel);
        std::atomic_thread_fence(std::memory_order_release);
        m_->garage = g;
        m_->garageSeq.fetch_add(1, std::memory_order_release);
    }

    bool phoneThere(uint64_t now) const {
        return m_ && m_->phones.load() && bridgeThere(now);
    }
    bool bridgeThere(uint64_t now) const {  // ViceLink is open, with or without a phone
        if (!m_) return false;
        const uint64_t seen = m_->bridgeAlive.load();
        return seen && (seen > now || now - seen < ALIVE_MS);
    }

    Shared* raw() { return m_; }
    bool wrongVersion = false;

private:
    HANDLE map_ = nullptr;
    Shared* m_ = nullptr;
};

}  // namespace carlink
