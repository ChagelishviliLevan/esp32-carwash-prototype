#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <cstdio>
#include <cstring>

#if !__has_include("config.h")
#error Copy config.example.h to config.h before building.
#endif
#include "config.h"

namespace {

constexpr uint8_t kCoinPin = 19;
constexpr uint8_t kCreditPin = 2;
constexpr uint8_t kStartPin = 5;
constexpr uint8_t kCreditCommand = '2';
constexpr uint8_t kStartCommand = '1';
constexpr uint32_t kPulseLeadMs = 5;
constexpr uint32_t kPulseHighMs = 50;
constexpr uint32_t kWifiRetryMs = 10000;
constexpr uint32_t kMqttMinRetryMs = 1000;
constexpr uint32_t kMqttMaxRetryMs = 16000;
constexpr uint16_t kMaxPendingCoinPulses = 256;

portMUX_TYPE coinMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint16_t pendingCoinPulses = 0;
uint32_t lastCoinEdgeUs = 0;
bool haveCoinEdge = false;

enum class PulsePhase { Idle, Lead, High };
PulsePhase pulsePhase = PulsePhase::Idle;
uint8_t pulsePin = kCreditPin;
uint32_t pulsePhaseStartedMs = 0;
bool startArmed = false;
bool startRequested = false;
bool testCreditRequested = false;

WiFiClient tcp;
PubSubClient mqtt(tcp);
char mqttClientId[24];
bool networkConfigured = false;
uint32_t lastWifiAttemptMs = 0;
uint32_t lastMqttAttemptMs = 0;
uint32_t mqttRetryMs = 0;

void ARDUINO_ISR_ATTR captureCoinEdge() {
    portENTER_CRITICAL_ISR(&coinMux);
    const uint32_t nowUs = micros();
    if (!haveCoinEdge || nowUs - lastCoinEdgeUs >= kCoinDebounceUs) {
        if (pendingCoinPulses < kMaxPendingCoinPulses) {
            pendingCoinPulses = pendingCoinPulses + 1;
        }
        lastCoinEdgeUs = nowUs;
        haveCoinEdge = true;
    }
    portEXIT_CRITICAL_ISR(&coinMux);
}

bool takeCoinPulse() {
    portENTER_CRITICAL(&coinMux);
    const bool available = pendingCoinPulses != 0;
    if (available) {
        pendingCoinPulses = pendingCoinPulses - 1;
    }
    portEXIT_CRITICAL(&coinMux);
    return available;
}

void onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (length != 1 || std::strcmp(topic, kMqttCommandTopic) != 0) {
        return;
    }

    if (payload[0] == kCreditCommand && kAllowMqttTestCredit) {
        testCreditRequested = true;
    } else if (payload[0] == kStartCommand && startArmed) {
        startRequested = true;
    }
}

void beginPulse(uint8_t pin, uint32_t nowMs) {
    pulsePin = pin;
    digitalWrite(pulsePin, LOW);
    pulsePhaseStartedMs = nowMs;
    pulsePhase = PulsePhase::Lead;
}

bool serviceOutputs(uint32_t nowMs) {
    if (pulsePhase == PulsePhase::Lead) {
        if (nowMs - pulsePhaseStartedMs >= kPulseLeadMs) {
            digitalWrite(pulsePin, HIGH);
            pulsePhaseStartedMs = nowMs;
            pulsePhase = PulsePhase::High;
        }
        return true;
    }

    if (pulsePhase == PulsePhase::High) {
        if (nowMs - pulsePhaseStartedMs >= kPulseHighMs) {
            digitalWrite(pulsePin, LOW);
            pulsePhase = PulsePhase::Idle;
            if (pulsePin == kCreditPin) {
                startArmed = true;
            }
        }
        return true;
    }

    if (startRequested) {
        startRequested = false;
        startArmed = false;
        beginPulse(kStartPin, nowMs);
        return true;
    }

    if (takeCoinPulse()) {
        beginPulse(kCreditPin, nowMs);
        return true;
    }

    if (testCreditRequested) {
        testCreditRequested = false;
        beginPulse(kCreditPin, nowMs);
        return true;
    }

    return false;
}

void serviceNetwork(uint32_t nowMs) {
    if (!networkConfigured) {
        return;
    }

    if (WiFi.status() != WL_CONNECTED) {
        if (tcp.connected()) {
            tcp.stop();
        }
        if (nowMs - lastWifiAttemptMs >= kWifiRetryMs) {
            lastWifiAttemptMs = nowMs;
            WiFi.begin(kWifiSsid, kWifiPassword);
        }
        return;
    }

    if (mqtt.connected()) {
        mqtt.loop();
        return;
    }

    if (nowMs - lastMqttAttemptMs < mqttRetryMs) {
        return;
    }

    if (mqtt.connect(mqttClientId, kMqttUsername, kMqttPassword) && mqtt.subscribe(kMqttCommandTopic)) {
        mqttRetryMs = kMqttMinRetryMs;
    } else {
        tcp.stop();
        if (mqttRetryMs == 0) {
            mqttRetryMs = kMqttMinRetryMs;
        } else if (mqttRetryMs < kMqttMaxRetryMs) {
            mqttRetryMs *= 2;
        }
    }
    lastMqttAttemptMs = millis();
}

}  // namespace

void setup() {
    pinMode(kCreditPin, OUTPUT);
    pinMode(kStartPin, OUTPUT);
    digitalWrite(kCreditPin, LOW);
    digitalWrite(kStartPin, LOW);
    pinMode(kCoinPin, INPUT);  // The PCB supplies the pull-up on this input.
    attachInterrupt(digitalPinToInterrupt(kCoinPin), captureCoinEdge, FALLING);

    IPAddress brokerIp;
    networkConfigured = kWifiSsid[0] && kWifiPassword[0] && kMqttUsername[0] && kMqttPassword[0]
        && kMqttBrokerPort && kMqttCommandTopic[0] && !std::strpbrk(kMqttCommandTopic, "+#")
        && brokerIp.fromString(kMqttBrokerIp);
    if (!networkConfigured) {
        return;
    }

    std::snprintf(mqttClientId, sizeof(mqttClientId), "bench-%012llx", static_cast<unsigned long long>(ESP.getEfuseMac()));
    tcp.setConnectionTimeout(500);
    mqtt.setSocketTimeout(1);
    mqtt.setServer(brokerIp, kMqttBrokerPort);
    mqtt.setCallback(onMqttMessage);
    WiFi.mode(WIFI_STA);
    lastWifiAttemptMs = millis();
    WiFi.begin(kWifiSsid, kWifiPassword);
}

void loop() {
    const uint32_t nowMs = millis();
    // Network I/O can block. Service it between output pulses.
    if (!serviceOutputs(nowMs)) {
        serviceNetwork(nowMs);
    }
    delay(1);
}
