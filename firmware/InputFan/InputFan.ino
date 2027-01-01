#include <Arduino.h>
#include <BLE.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <array>
#include <mutex>
#include <optional>

#include "FanControl.h"
#include "FirmwareUpdate.h"

#include "Dimmer.h"

namespace {
using namespace input_fan;
constexpr char DeviceName[] = "Input Fan";
const BLEUUID UartService("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
const BLEUUID CommandUuid("6e400002-b5a3-f393-e0a9-e50e24dcca9e");
const BLEUUID StatusUuid("6e400003-b5a3-f393-e0a9-e50e24dcca9e");
const BLEUUID UpdateServiceUuid("d8db21d0-7224-4f37-9f8d-4c19715386a0");
const BLEUUID UpdateCommandUuid("d8db21d1-7224-4f37-9f8d-4c19715386a0");
const BLEUUID UpdateDataUuid("d8db21d2-7224-4f37-9f8d-4c19715386a0");
const BLEUUID UpdateStatusUuid("d8db21d3-7224-4f37-9f8d-4c19715386a0");
const BLEUUID UpdateChallengeUuid("d8db21d4-7224-4f37-9f8d-4c19715386a0");

FirmwareUpdate firmwareUpdate;
std::mutex stateMutex;
std::optional<uint16_t> controller;
QueueHandle_t commands = nullptr;
BLECharacteristic statusCharacteristic;

void formatStatus(char (&message)[20]) {
    auto state = snapshot();
    snprintf(message, sizeof(message), "SPEED:%u TARGET:%u\n",
             static_cast<unsigned>(state.active), static_cast<unsigned>(state.target));
}

void connected(BLEServer server, const BLEConnInfo &connection) {
    {
        std::lock_guard lock(stateMutex);
        if (!controller.has_value()) {
            controller = connection.getHandle();
            return;
        }
    }
    server.disconnect(connection.getHandle());
}

void disconnected(BLEServer, const BLEConnInfo &connection, uint8_t) {
    std::lock_guard lock(stateMutex);
    if (controller == connection.getHandle()) {
        controller.reset();
        xQueueReset(commands);
        setSpeed(Speed::Off);
        firmwareUpdate.cancel();
    }
}

void receiveCommand(BLECharacteristic &characteristic, const BLEConnInfo &connection) {
    size_t length = 0;
    const uint8_t *data = characteristic.getValue(&length);
    Command command = input_fan::parseCommand(
        data ? std::string_view(reinterpret_cast<const char *>(data), length) : std::string_view{});

    std::lock_guard lock(stateMutex);
    if (controller != connection.getHandle()) {
        return;
    }
    if (firmwareUpdate.blocksFan() && command.type == CommandType::SetSpeed && command.speed != Speed::Off) {
        command = {CommandType::QueueFull};
    }
    // Off takes priority over all buffered commands and cancels any active transition.
    if (command.type == CommandType::SetSpeed && command.speed == Speed::Off) {
        xQueueReset(commands);
        setSpeed(Speed::Off);
    }
    if (xQueueSend(commands, &command, 0) != pdTRUE) {
        xQueueReset(commands);
        setSpeed(Speed::Off);
        command = {CommandType::QueueFull};
        xQueueSend(commands, &command, 0);
    }
}

uint32_t readUint32(const uint8_t *data) {
    return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

bool configureFirmwareUpdates(BLEServer &server) {
    BLEService service = server.createService(UpdateServiceUuid);
    if (!service) {
        return false;
    }
    BLECharacteristic command = service.createCharacteristic(UpdateCommandUuid, BLEProperty::Write, BLEPermission::WriteOpen);
    BLECharacteristic data = service.createCharacteristic(UpdateDataUuid, BLEProperty::Write, BLEPermission::WriteOpen);
    BLECharacteristic status = service.createCharacteristic(UpdateStatusUuid, BLEProperty::Read, BLEPermission::ReadOpen);
    BLECharacteristic challenge = service.createCharacteristic(UpdateChallengeUuid, BLEProperty::Read, BLEPermission::ReadOpen);
    if (!command || !data || !status || !challenge) {
        return false;
    }

    challenge.onRead([](BLECharacteristic &characteristic, const BLEConnInfo &) {
        uint8_t value[16];
        {
            std::lock_guard lock(stateMutex);
            firmwareUpdate.issueChallenge(value);
        }
        characteristic.setValue(value, sizeof(value));
    });

    command.onWrite([](BLECharacteristic &characteristic, const BLEConnInfo &connection) {
        size_t length = 0;
        const uint8_t *value = characteristic.getValue(&length);
        std::lock_guard lock(stateMutex);
        if (controller != connection.getHandle() || !value || length == 0) {
            return;
        }
        if (value[0] == 1 && firmwareUpdate.authorize(value + 1, length - 1)) {
            xQueueReset(commands);
            setSpeed(Speed::Off);
            firmwareUpdate.start(readUint32(value + 1), value + 5);
        } else if (value[0] == 2 && length == 1) {
            firmwareUpdate.finish();
        } else if (value[0] == 3 && length == 1) {
            firmwareUpdate.cancel();
        }
    });
    data.onWrite([](BLECharacteristic &characteristic, const BLEConnInfo &connection) {
        size_t length = 0;
        const uint8_t *value = characteristic.getValue(&length);
        std::lock_guard lock(stateMutex);
        if (controller == connection.getHandle() && value && length > 4) {
            firmwareUpdate.write(readUint32(value), value + 4, length - 4);
        }
    });
    status.onRead([](BLECharacteristic &characteristic, const BLEConnInfo &) {
        char message[32];
        {
            std::lock_guard lock(stateMutex);
            firmwareUpdate.formatStatus(message);
        }
        characteristic.setValue(reinterpret_cast<const uint8_t *>(message), strlen(message));
    });
    return true;
}

bool startBluetooth() {
    if (!BLE.begin(DeviceName)) {
        return false;
    }

    BLEServer server = BLE.createServer();
    if (!server) {
        return false;
    }
    server.onConnect(connected);
    server.onDisconnect(disconnected);
    server.advertiseOnDisconnect(true);

    BLEService service = server.createService(UartService);
    if (!service) {
        return false;
    }
    BLECharacteristic commandCharacteristic = service.createCharacteristic(CommandUuid, BLEProperty::Write, BLEPermission::WriteOpen);
    statusCharacteristic = service.createCharacteristic(StatusUuid, BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
    if (!commandCharacteristic || !statusCharacteristic) {
        return false;
    }
    commandCharacteristic.onWrite(receiveCommand);
    statusCharacteristic.onRead([](BLECharacteristic &characteristic, const BLEConnInfo &) {
        char message[20];
        {
            std::lock_guard lock(stateMutex);
            formatStatus(message);
        }
        characteristic.setValue(reinterpret_cast<const uint8_t *>(message), strlen(message));
    });

    if ((firmwareUpdate.enabled() && !configureFirmwareUpdates(server)) || !server.start()) {
        return false;
    }
    BLEAdvertising advertising = server.getAdvertising();
    BLEAdvertisementData advertiseData;
    advertiseData.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
    advertiseData.setPartialServices(UartService);
    advertising.setAdvertisementData(advertiseData);
    BLEAdvertisementData scanResponse;
    if (firmwareUpdate.enabled()) {
        scanResponse.setPartialServices(UpdateServiceUuid);
    }
    scanResponse.setName(DeviceName);
    advertising.setScanResponseData(scanResponse);
    advertising.setScanResponse(true);
    return static_cast<bool>(advertising.start());
}

}  // namespace

void setup() {
    if (!beginDimmer()) return;
    Serial.begin(115200);
    commands = xQueueCreate(8, sizeof(Command));
    if (commands == nullptr || !startBluetooth()) {
        Serial.println("Input Fan startup failed");
        return;
    }
    Serial.println("Input Fan ready, OFF");
}

void loop() {
    char message[20]{};
    std::optional<uint16_t> peer;
    bool reboot = false;
    {
        std::lock_guard lock(stateMutex);
        peer = controller;
        if (peer.has_value()) {
            static State previous{Speed::Off, Speed::Off, false};
            Command command{};
            bool hasCommand = xQueueReceive(commands, &command, 0) == pdTRUE;
            bool accepted = true;
            if (hasCommand && command.type == CommandType::SetSpeed) {
                accepted = setSpeed(command.speed);
            }
            State state = snapshot();
            bool speedChanged = previous.active != state.active || previous.target != state.target;
            previous = state;
            if (!accepted) {
                strcpy(message, "ERR NO ZC\n");
            } else if (hasCommand && command.type == CommandType::Invalid) {
                strcpy(message, "ERR COMMAND\n");
            } else if (hasCommand && command.type == CommandType::QueueFull) {
                strcpy(message, "ERR BUSY\n");
            } else if (hasCommand || speedChanged) {
                formatStatus(message);
            }
        }
        reboot = firmwareUpdate.readyToReboot(millis());
    }

    if (reboot) {
        ESP.restart();
    }
    if (peer.has_value() && message[0] != '\0') {
        statusCharacteristic.notify(*peer, reinterpret_cast<const uint8_t *>(message), strlen(message));
    }
    static uint32_t previousReport = 0;
    if (millis() - previousReport >= 1000) {
        previousReport = millis();
        auto m = takeMeasurements();
        auto state = snapshot();
        if (Serial && Serial.availableForWrite() >= 96) {
            Serial.printf("samples=%u gateHigh=%u GPIO5high=%u GPIO4high=%u sync=%d target=%u\n",
                          unsigned(m.samples), unsigned(m.requestedHigh), unsigned(m.observedHigh),
                          unsigned(m.zcHigh), state.synced, unsigned(state.target));
        }
    }
    delay(5);
}
