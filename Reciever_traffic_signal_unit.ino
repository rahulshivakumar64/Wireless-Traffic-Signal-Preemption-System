#include <Arduino.h>

// Set to 1 for LoRa (SX1278), or 0 for ESP-NOW (must match Transmitter)
#define USE_LORA 1

#if USE_LORA
#include <SPI.h>
#include <LoRa.h>
#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23
#define LORA_SS     5
#define LORA_RST   14
#define LORA_DIO0  26
#define LORA_BAND  433E6  // Must match Transmitter (433E6, 868E6, or 915E6)
#else
#include <WiFi.h>
#include <esp_now.h>
#endif

// Traffic Light Relay Pins (matching schematic)
#define RELAY_RED_PIN     25
#define RELAY_YELLOW_PIN  16
#define RELAY_GREEN_PIN   17
#define STATUS_LED_PIN     2

// Set to true if your relay module is Active-LOW (most optocoupler boards)
#define RELAY_ACTIVE_LOW true

// Timing Constants (milliseconds)
const unsigned long NORMAL_RED_MS      = 5000;
const unsigned long NORMAL_YELLOW_MS   = 2000;
const unsigned long NORMAL_GREEN_MS    = 5000;
const unsigned long PREEMPT_HOLD_MS    = 8000; // Auto-resume if no packet received within this time

// Must match Transmitter packet structure exactly
typedef struct __attribute__((packed)) {
  uint8_t  vehicleId;
  bool     priorityActive;
  uint32_t sequence;
} EmergencyPacket;

// Traffic Light States
enum LightState {
  STATE_RED,
  STATE_GREEN,
  STATE_YELLOW,
  STATE_EMERGENCY_GREEN
};

LightState currentState = STATE_RED;
unsigned long stateStartTime = 0;
unsigned long lastEmergencyPacketTime = 0;
bool emergencyMode = false;
uint32_t lastSeq = 0;

// Helper to drive active-LOW or active-HIGH relays
void setRelay(uint8_t pin, bool on) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(pin, on ? LOW : HIGH);
  } else {
    digitalWrite(pin, on ? HIGH : LOW);
  }
}

void setLights(bool red, bool yellow, bool green) {
  setRelay(RELAY_RED_PIN, red);
  setRelay(RELAY_YELLOW_PIN, yellow);
  setRelay(RELAY_GREEN_PIN, green);
}

void handleEmergencyPacket(const EmergencyPacket &pkt) {
  if (pkt.sequence == lastSeq) return; // Ignore duplicate sequence
  lastSeq = pkt.sequence;

  Serial.printf("[RX] Vehicle=%u | Seq=%lu | Priority=%s\n",
                pkt.vehicleId,
                (unsigned long)pkt.sequence,
                pkt.priorityActive ? "ACTIVE" : "CLEAR");

  if (pkt.priorityActive) {
    emergencyMode = true;
    lastEmergencyPacketTime = millis();
    if (currentState != STATE_EMERGENCY_GREEN) {
      currentState = STATE_EMERGENCY_GREEN;
      setLights(false, false, true);
      digitalWrite(STATUS_LED_PIN, HIGH);
      Serial.println(">>> EMERGENCY PREEMPTION: FORCING GREEN <<<");
    }
  } else {
    if (emergencyMode) {
      emergencyMode = false;
      currentState = STATE_YELLOW;
      stateStartTime = millis();
      setLights(false, true, false);
      digitalWrite(STATUS_LED_PIN, LOW);
      Serial.println(">>> EMERGENCY CLEARED: RESUMING NORMAL CYCLE <<<");
    }
  }
}

#if !USE_LORA
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
#else
void onDataRecv(const uint8_t *mac_addr, const uint8_t *data, int len) {
#endif
  if (len == sizeof(EmergencyPacket)) {
    EmergencyPacket pkt;
    memcpy(&pkt, data, sizeof(pkt));
    handleEmergencyPacket(pkt);
  }
}
#endif

void initWireless() {
#if USE_LORA
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_BAND)) {
    Serial.println("[LoRa] Init failed! Check SX1278 wiring.");
    while (true) {
      digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
      delay(150);
    }
  }
  LoRa.setSyncWord(0xF3);
  Serial.println("[LoRa] SX1278 Receiver ready at 433 MHz.");
#else
  WiFi.mode(WIFI_STA);
  Serial.print("Receiver MAC Address: ");
  Serial.println(WiFi.macAddress());
  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] Init failed!");
    while (true) { delay(500); }
  }
  esp_now_register_recv_cb(onDataRecv);
  Serial.println("[ESP-NOW] Receiver ready.");
#endif
}

void pollLoRa() {
#if USE_LORA
  int packetSize = LoRa.parsePacket();
  if (packetSize == sizeof(EmergencyPacket)) {
    EmergencyPacket pkt;
    uint8_t *ptr = (uint8_t *)&pkt;
    for (size_t i = 0; i < sizeof(EmergencyPacket) && LoRa.available(); i++) {
      ptr[i] = LoRa.read();
    }
    handleEmergencyPacket(pkt);
  }
#endif
}

void updateTrafficCycle() {
  unsigned long now = millis();

  if (emergencyMode) {
    // Auto-resume normal cycle if transmitter stops sending within hold window
    if (now - lastEmergencyPacketTime >= PREEMPT_HOLD_MS) {
      emergencyMode = false;
      currentState = STATE_YELLOW;
      stateStartTime = now;
      setLights(false, true, false);
      digitalWrite(STATUS_LED_PIN, LOW);
      Serial.println(">>> PREEMPT TIMEOUT: RESUMING NORMAL CYCLE <<<");
    }
    return;
  }

  switch (currentState) {
    case STATE_RED:
      if (now - stateStartTime >= NORMAL_RED_MS) {
        currentState = STATE_GREEN;
        stateStartTime = now;
        setLights(false, false, true);
      }
      break;

    case STATE_GREEN:
      if (now - stateStartTime >= NORMAL_GREEN_MS) {
        currentState = STATE_YELLOW;
        stateStartTime = now;
        setLights(false, true, false);
      }
      break;

    case STATE_YELLOW:
      if (now - stateStartTime >= NORMAL_YELLOW_MS) {
        currentState = STATE_RED;
        stateStartTime = now;
        setLights(true, false, false);
      }
      break;

    default:
      currentState = STATE_RED;
      stateStartTime = now;
      setLights(true, false, false);
      break;
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_RED_PIN, OUTPUT);
  pinMode(RELAY_YELLOW_PIN, OUTPUT);
  pinMode(RELAY_GREEN_PIN, OUTPUT);
  pinMode(STATUS_LED_PIN, OUTPUT);

  digitalWrite(STATUS_LED_PIN, LOW);
  setLights(true, false, false); // Start on Red
  stateStartTime = millis();

  initWireless();
  Serial.println("ESP32 Traffic Signal Controller Receiver initialized.");
}

void loop() {
  pollLoRa();
  updateTrafficCycle();
}