#include <Arduino.h>

// Set to 1 for LoRa (SX1278), or 0 for ESP-NOW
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
#define LORA_BAND  433E6  // Use 868E6 for Europe / 915E6 for US
#else
#include <WiFi.h>
#include <esp_now.h>
// Replace with your Receiver ESP32 MAC address (or keep broadcast FF:FF:FF:FF:FF:FF)
uint8_t receiverAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
#endif

// Pin Definitions
#define EMERGENCY_BTN_PIN  4
#define STATUS_LED_PIN     2

// Debounce & Transmit Timing
const unsigned long DEBOUNCE_DELAY_MS = 50;
const unsigned long REPEAT_TX_MS      = 1000;

// Emergency Priority Packet Structure
typedef struct __attribute__((packed)) {
  uint8_t  vehicleId;
  bool     priorityActive;
  uint32_t sequence;
} EmergencyPacket;

// State Variables
int lastButtonReading          = HIGH;
int stableButtonState          = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long lastTxTime       = 0;

bool emergencyActive = false;
uint32_t packetSeq   = 0;

#if !USE_LORA
void onDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("[ESP-NOW] Delivery Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "SUCCESS" : "FAIL");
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
  Serial.println("[LoRa] SX1278 ready at 433 MHz.");
#else
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] Init failed!");
    while (true) { delay(500); }
  }
  esp_now_register_send_cb(onDataSent);

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("[ESP-NOW] Failed to add peer.");
    return;
  }
  Serial.println("[ESP-NOW] Ready.");
#endif
}

void transmitPriority(bool active) {
  EmergencyPacket pkt;
  pkt.vehicleId      = 1;
  pkt.priorityActive = active;
  pkt.sequence       = ++packetSeq;

#if USE_LORA
  LoRa.beginPacket();
  LoRa.write((uint8_t *)&pkt, sizeof(pkt));
  LoRa.endPacket();
  Serial.printf("[LoRa TX] Seq=%lu | Priority=%s\n",
                (unsigned long)pkt.sequence, active ? "ACTIVE" : "CLEAR");
#else
  esp_err_t res = esp_now_send(receiverAddress, (uint8_t *)&pkt, sizeof(pkt));
  Serial.printf("[ESP-NOW TX] Seq=%lu | Priority=%s | err=%d\n",
                (unsigned long)pkt.sequence, active ? "ACTIVE" : "CLEAR", res);
#endif
}

void readDebouncedButton() {
  int reading = digitalRead(EMERGENCY_BTN_PIN);

  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_DELAY_MS) {
    if (reading != stableButtonState) {
      stableButtonState = reading;

      // Toggle emergency priority on each button press (LOW when pressed)
      if (stableButtonState == LOW) {
        emergencyActive = !emergencyActive;
        digitalWrite(STATUS_LED_PIN, emergencyActive ? HIGH : LOW);
        transmitPriority(emergencyActive);
        lastTxTime = millis();
      }
    }
  }

  lastButtonReading = reading;
}

void setup() {
  Serial.begin(115200);
  pinMode(EMERGENCY_BTN_PIN, INPUT_PULLUP);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);

  initWireless();
  Serial.println("ESP32 Emergency Vehicle Transmitter initialized.");
}

void loop() {
  readDebouncedButton();

  // Periodically re-transmit while emergency priority is active
  if (emergencyActive && (millis() - lastTxTime >= REPEAT_TX_MS)) {
    transmitPriority(true);
    lastTxTime = millis();
  }
}