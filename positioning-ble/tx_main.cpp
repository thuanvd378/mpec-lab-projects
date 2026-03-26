/*
 * BLE Transmitter (Advertiser)
 * Board: ESP32-S3 DevKitC-1 N16R8
 *
 * Phát BLE advertisement liên tục với tên và Service UUID cố định,
 * để board thu (Scanner) có thể đo RSSI và tính khoảng cách.
 */

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ====== CẤU HÌNH ======
#define DEVICE_NAME    "BLE-TX-01"                          // Tên hiển thị khi scan
#define SERVICE_UUID   "4fafc201-1fb5-459e-8fcc-c5c9c331914b"  // UUID để bên thu lọc đúng thiết bị
#define ADV_INTERVAL_MIN  160   // 100ms  (đơn vị 0.625ms → 160 * 0.625 = 100ms)
#define ADV_INTERVAL_MAX  320   // 200ms

// LED pins (ESP32-S3 DevKitC)
#define PIN_RGB  48   // NeoPixel RGB LED
#define PIN_LED   2   // LED thường

// ====== BIẾN TOÀN CỤC ======
BLEServer *pServer = nullptr;

// ====== SETUP ======
void setup() {
  Serial.begin(115200);

  // Khởi tạo LED
  pinMode(PIN_LED, OUTPUT);
  neopixelWrite(PIN_RGB, 0, 0, 0);
  digitalWrite(PIN_LED, LOW);

  // Chờ Serial (USB CDC)
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 3000) {
    delay(10);
  }
  delay(300);

  Serial.println();
  Serial.println("=============================");
  Serial.println("   BLE TRANSMITTER (TX)");
  Serial.println("=============================");
  Serial.printf("Device Name : %s\n", DEVICE_NAME);
  Serial.printf("Service UUID: %s\n", SERVICE_UUID);
  Serial.println();

  // --- Khởi tạo BLE ---
  Serial.println("[BLE] Initializing...");
  BLEDevice::init(DEVICE_NAME);

  // Đặt công suất phát tối đa (+9 dBm) để tín hiệu ổn định
  BLEDevice::setPower(ESP_PWR_LVL_P9);
  Serial.println("[BLE] TX Power set to +9 dBm");

  // Tạo BLE Server
  pServer = BLEDevice::createServer();

  // Tạo Service (bắt buộc để UUID xuất hiện trong advertisement)
  BLEService *pService = pServer->createService(SERVICE_UUID);
  pService->start();

  // --- Cấu hình Advertising ---
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);

  // Đặt khoảng thời gian phát advertisement
  pAdvertising->setMinInterval(ADV_INTERVAL_MIN);
  pAdvertising->setMaxInterval(ADV_INTERVAL_MAX);

  // Bắt đầu phát
  BLEDevice::startAdvertising();

  Serial.println("[BLE] Advertising STARTED!");
  Serial.printf("[BLE] Interval: %d - %d (x0.625ms)\n",
                ADV_INTERVAL_MIN, ADV_INTERVAL_MAX);
  Serial.println();
  Serial.println(">>> Đang phát BLE... Board thu có thể scan để đọc RSSI <<<");
  Serial.println();

  // LED xanh lá = đang phát
  neopixelWrite(PIN_RGB, 0, 80, 0);
  digitalWrite(PIN_LED, HIGH);
}

// ====== LOOP ======
void loop() {
  // Heartbeat: nháy LED mỗi giây để biết board đang chạy
  static unsigned long lastBlink = 0;
  static bool ledOn = true;

  if (millis() - lastBlink >= 1000) {
    lastBlink = millis();
    ledOn = !ledOn;

    if (ledOn) {
      neopixelWrite(PIN_RGB, 0, 80, 0);  // Xanh lá
      digitalWrite(PIN_LED, HIGH);
    } else {
      neopixelWrite(PIN_RGB, 0, 0, 0);   // Tắt
      digitalWrite(PIN_LED, LOW);
    }
  }
}