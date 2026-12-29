// ======================================================================
//  Robot vacuum firmware — ESP32 takes over an ILIFE V55 Pro mainboard
//  with the STM32F091 held in reset.
//
//  Core 1: 100 Hz control loop. Never blocks, never touches the network.
//  Core 0: Wi-Fi, MQTT, OTA. May block freely; the robot does not care.
// ======================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>

#include "config.h"
#include "types.h"
#include "behaviour.h"
#include "hal.h"

static Behaviour brain;
static Sensors   sensors;
static WiFiClient net;
static PubSubClient mqtt(net);

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile Command queued = Command::None;
static volatile uint32_t last_loop_ms = 0;

static const char* T_STATE = "robovac/state";
static const char* T_CMD   = "robovac/command";
static const char* T_FAN   = "robovac/fan_speed/set";
static const char* T_AVAIL = "robovac/available";

// ---------------------------------------------------------------- core 1
static void control_task(void*) {
  const TickType_t period = pdMS_TO_TICKS(1000 / CONTROL_HZ);
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    Command c;
    portENTER_CRITICAL(&mux);
    c = queued;
    queued = Command::None;
    portEXIT_CRITICAL(&mux);
    if (c != Command::None) brain.command(c);

    hal::read(sensors);
    hal::apply(brain.step(sensors));

    last_loop_ms = millis();
    vTaskDelayUntil(&wake, period);
  }
}

// ---------------------------------------------------------------- core 0
static void publish_state() {
  char buf[192];
  snprintf(buf, sizeof(buf),
           "{\"state\":\"%s\",\"battery_level\":%u,\"fan_speed\":\"%s\"}",
           state_name(brain.state()), sensors.battery_pct,
           brain.fan_high() ? "high" : "low");
  mqtt.publish(T_STATE, buf, true);
}

static void publish_discovery() {
  char buf[640];
  snprintf(buf, sizeof(buf),
    "{\"name\":\"%s\",\"schema\":\"state\",\"unique_id\":\"%s\","
    "\"command_topic\":\"%s\",\"state_topic\":\"%s\","
    "\"set_fan_speed_topic\":\"%s\","
    "\"availability_topic\":\"%s\","
    "\"fan_speed_list\":[\"low\",\"high\"],"
    "\"supported_features\":[\"start\",\"stop\",\"pause\",\"return_home\","
    "\"battery\",\"status\",\"fan_speed\"],"
    "\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\","
    "\"manufacturer\":\"ILIFE\",\"model\":\"V55 Pro (ESP32 conversion)\"}}",
    DEVICE_NAME, DEVICE_ID, T_CMD, T_STATE, T_FAN, T_AVAIL,
    DEVICE_ID, DEVICE_NAME);
  mqtt.publish("homeassistant/vacuum/" DEVICE_ID "/config", buf, true);
}

static void enqueue(Command c) {
  portENTER_CRITICAL(&mux);
  queued = c;
  portEXIT_CRITICAL(&mux);
}

static void on_message(char* topic, byte* payload, unsigned int len) {
  String p;
  for (unsigned int i = 0; i < len; ++i) p += static_cast<char>(payload[i]);

  if (!strcmp(topic, T_FAN)) {
    enqueue(p == "high" ? Command::FanHigh : Command::FanLow);
    return;
  }
  if      (p == "start")          enqueue(Command::Start);
  else if (p == "stop")           enqueue(Command::Stop);
  else if (p == "pause")          enqueue(Command::Pause);
  else if (p == "return_to_base") enqueue(Command::Dock);
  else if (p == "clean_spot")     enqueue(Command::Spot);
}

static void mqtt_reconnect() {
  if (mqtt.connected()) return;
  if (mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASS, T_AVAIL, 0, true, "offline")) {
    mqtt.publish(T_AVAIL, "online", true);
    mqtt.subscribe(T_CMD);
    mqtt.subscribe(T_FAN);
    publish_discovery();
  }
}

void setup() {
  Serial.begin(115200);
  hal::setup();                       // takes the board, motors off

  xTaskCreatePinnedToCore(control_task, "control", 4096, nullptr, 5, nullptr, 1);

  WiFi.mode(WIFI_STA);
  WiFi.begin();                       // credentials from NVS, or add them here
  ArduinoOTA.setHostname(DEVICE_ID);
  ArduinoOTA.onStart([] { hal::all_stop(); });   // never flash while driving
  ArduinoOTA.begin();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(on_message);
}

void loop() {
  ArduinoOTA.handle();
  mqtt_reconnect();
  mqtt.loop();

  static uint32_t last_pub = 0;
  if (millis() - last_pub > 2000) { last_pub = millis(); publish_state(); }

  // Watchdog: if the control task has stopped servicing the motors,
  // cut them. A wedged robot is recoverable; one driving blind is not.
  if (millis() - last_loop_ms > WATCHDOG_MS) {
    hal::all_stop();
    Serial.println("control loop stalled - motors cut");
  }

  delay(10);
}
