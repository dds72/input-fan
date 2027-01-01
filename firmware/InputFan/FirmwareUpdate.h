#pragma once

#include <esp_ota_ops.h>
#include <psa/crypto.h>
#include <cstddef>
#include <cstdint>

namespace input_fan {

class FirmwareUpdate {
public:
    bool enabled() const;
    bool blocksFan() const { return active_ || rebootPending_; }
    bool readyToReboot(uint32_t now) const;
    void issueChallenge(uint8_t (&challenge)[16]);
    bool authorize(const uint8_t *manifest, size_t length);
    void start(uint32_t size, const uint8_t *digest);
    void write(uint32_t offset, const uint8_t *data, size_t length);
    void finish();
    void cancel();
    void formatStatus(char (&message)[32]) const;

private:
    const esp_partition_t *partition_ = nullptr;
    esp_ota_handle_t handle_ = 0;
    psa_hash_operation_t hash_ = PSA_HASH_OPERATION_INIT;
    uint8_t challenge_[16]{};
    uint8_t expectedDigest_[32]{};
    uint32_t expected_ = 0;
    uint32_t received_ = 0;
    uint32_t committedAt_ = 0;
    bool challengeIssued_ = false;
    bool active_ = false;
    bool rebootPending_ = false;
    const char *status_ = "IDLE";

    void fail(const char *error);
};

}  // namespace input_fan
