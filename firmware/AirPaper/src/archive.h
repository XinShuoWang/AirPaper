#pragma once
#include <stddef.h>
#include <stdint.h>

namespace airpaper {

// One archive per reset. Bytes delivered to the sink are provisional until
// finish() AND the transport and JPEG decoder have all reported success.
class Archive {
public:
    using Write = bool (*)(void *, const uint8_t *, size_t);
    static constexpr size_t MaxPhoto = 32u * 1024 * 1024;
    static constexpr size_t MaxArchive = 36u * 1024 * 1024;

    void reset(Write write, void *context);
    bool feed(const uint8_t *data, size_t size);
    bool finish();
    size_t photoBytes() const { return sent_; }

private:
    enum class Phase { Header, Name, Prefix, Payload, Tail, Closed };

    bool header();
    bool name();
    bool payload(const uint8_t *p, size_t n);
    bool fail() { phase_ = Phase::Closed; return false; }

    Phase phase_ = Phase::Closed;
    Write write_ = nullptr;
    void *context_ = nullptr;
    size_t total_ = 0, sent_ = 0;
    char format_ = 0; // last digit of 070707 (odc), 070701 (newc), 070702 (crc)
    uint8_t buf_[1024]; // reused for header, NUL-terminated path, then magic
    size_t used_ = 0, need_ = 6, padding_ = 0;
    uint32_t mode_ = 0, expected_ = 0, sum_ = 0;
    size_t size_ = 0, left_ = 0;
    bool sidecar_ = false;
};

} // namespace airpaper
