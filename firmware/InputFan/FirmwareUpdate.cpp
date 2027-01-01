#include "FirmwareUpdate.h"

#include <Arduino.h>
#include <esp_random.h>
#include <array>
#include <cstdio>
#include <cstring>

#include "UpdateKey.h"

namespace input_fan {

bool FirmwareUpdate::enabled() const {
    return UpdateKey.size() == 65;
}

bool FirmwareUpdate::readyToReboot(uint32_t now) const {
    return rebootPending_ && now - committedAt_ >= 2000;
}

void FirmwareUpdate::issueChallenge(uint8_t (&challenge)[16]) {
    esp_fill_random(challenge_, sizeof(challenge_));
    memcpy(challenge, challenge_, sizeof(challenge_));
    challengeIssued_ = true;
}

bool FirmwareUpdate::authorize(const uint8_t *manifest, size_t length) {
    if (!enabled() || !challengeIssued_ || length != 100 || rebootPending_) {
        status_ = "ERR:AUTH";
        return false;
    }
    challengeIssued_ = false;

    // Authenticate the one-time challenge, image size and SHA-256 digest.
    uint8_t message[52];
    memcpy(message, challenge_, sizeof(challenge_));
    memcpy(message + sizeof(challenge_), manifest, 36);

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    mbedtls_svc_key_id_t key = MBEDTLS_SVC_KEY_ID_INIT;

    bool valid = false;
    if (psa_crypto_init() == PSA_SUCCESS &&
        psa_import_key(&attributes, UpdateKey.data(), UpdateKey.size(), &key) == PSA_SUCCESS) {
        valid = psa_verify_message(key, PSA_ALG_ECDSA(PSA_ALG_SHA_256), message, sizeof(message),
                               manifest + 36, 64) == PSA_SUCCESS;
        psa_destroy_key(key);
    }
    psa_reset_key_attributes(&attributes);
    if (!valid) {
        status_ = "ERR:AUTH";
    }
    return valid;
}

void FirmwareUpdate::start(uint32_t size, const uint8_t *digest) {
    if (rebootPending_) {
        return;
    }
    cancel();
    partition_ = esp_ota_get_next_update_partition(nullptr);
    if (!partition_ || size == 0 || size > partition_->size) {
        status_ = "ERR:SIZE";
        return;
    }

    if (psa_hash_setup(&hash_, PSA_ALG_SHA_256) != PSA_SUCCESS) {
        status_ = "ERR:HASH";
        return;
    }
    if (esp_ota_begin(partition_, OTA_WITH_SEQUENTIAL_WRITES, &handle_) != ESP_OK) {
        psa_hash_abort(&hash_);
        status_ = "ERR:BEGIN";
        return;
    }

    memcpy(expectedDigest_, digest, sizeof(expectedDigest_));
    expected_ = size;
    received_ = 0;
    active_ = true;
    status_ = "RX";
}

void FirmwareUpdate::write(uint32_t offset, const uint8_t *data, size_t length) {
    if (!active_) {
        return;
    }
    if (offset != received_ || length == 0 || length > expected_ - received_) {
        fail("ERR:OFFSET");
        return;
    }
    if (esp_ota_write(handle_, data, length) != ESP_OK) {
        fail("ERR:WRITE");
        return;
    }
    if (psa_hash_update(&hash_, data, length) != PSA_SUCCESS) {
        fail("ERR:HASH");
        return;
    }
    received_ += length;
}

void FirmwareUpdate::finish() {
    if (!active_) {
        return;
    }
    if (received_ != expected_) {
        fail("ERR:INCOMPLETE");
        return;
    }
    if (psa_hash_verify(&hash_, expectedDigest_, sizeof(expectedDigest_)) != PSA_SUCCESS) {
        fail("ERR:HASH");
        return;
    }

    active_ = false;
    if (esp_ota_end(handle_) != ESP_OK || esp_ota_set_boot_partition(partition_) != ESP_OK) {
        status_ = "ERR:IMAGE";
        return;
    }
    rebootPending_ = true;
    committedAt_ = millis();
    status_ = "DONE";
}

void FirmwareUpdate::cancel() {
    challengeIssued_ = false;
    if (active_) {
        esp_ota_abort(handle_);
        psa_hash_abort(&hash_);
        active_ = false;
    }
    if (!rebootPending_) {
        status_ = "IDLE";
    }
}

void FirmwareUpdate::fail(const char *error) {
    cancel();
    status_ = error;
}

void FirmwareUpdate::formatStatus(char (&message)[32]) const {
    if (active_) {
        snprintf(message, sizeof(message), "RX:%lu", static_cast<unsigned long>(received_));
    } else {
        snprintf(message, sizeof(message), "%s", status_);
    }
}

}  // namespace input_fan
