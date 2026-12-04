#pragma once

#include <stdint.h>

// Copy to config.h. Use an authenticated broker on an isolated bench LAN.
constexpr char kWifiSsid[] = "";
constexpr char kWifiPassword[] = "";
constexpr char kMqttBrokerIp[] = "";
constexpr uint16_t kMqttBrokerPort = 1883;
constexpr char kMqttUsername[] = "";
constexpr char kMqttPassword[] = "";
constexpr char kMqttCommandTopic[] = "bench/carwash/command";

// Enable MQTT-injected credit for bench testing with simulated coins.
constexpr bool kAllowMqttTestCredit = false;

// Adjust to the shortest valid space between falling edges on your acceptor.
constexpr uint32_t kCoinDebounceUs = 50000;
