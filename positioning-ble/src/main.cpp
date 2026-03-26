/*
 * BLE Receiver (Scanner) — Đo khoảng cách bằng RSSI
 * Board: ESP32-S3 DevKitC-1 N16R8
 *
 * Scan BLE advertisement từ board phát (BLE-TX-01),
 * đọc RSSI và tính khoảng cách dựa trên mô hình Path-Loss.
 *
 * Công thức:
 *   distance = 10 ^ ((RSSI_ref - RSSI_measured) / (10 * n))
 *
 * Trong đó:
 *   RSSI_ref  = RSSI đo được ở khoảng cách 1 mét (cần hiệu chuẩn)
 *   n         = hệ số suy hao (path-loss exponent)
 *              2.0 = không gian mở
 *              2.5 - 3.0 = trong nhà
 *              3.0 - 4.0 = nhiều vật cản
 */

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <math.h>

// ====== CẤU HÌNH ======
// Tên thiết bị phát cần tìm (phải khớp với board TX)
#define TARGET_DEVICE_NAME  "BLE-TX-01"

// Thời gian mỗi lần scan (giây)
#define SCAN_DURATION       3

// --- Thông số hiệu chuẩn RSSI → Khoảng cách ---
// RSSI đo được ở đúng 1 mét (hiệu chuẩn bằng cách đặt 2 board cách 1m rồi đọc RSSI)
#define RSSI_REF_1M         (-59)

// Hệ số suy hao môi trường (path-loss exponent)
// 2.0 = ngoài trời trống / 2.5 = trong phòng ít vật cản / 3.0+ = nhiều vật cản
#define PATH_LOSS_N         2.0

// --- Bộ lọc trung bình (giảm nhiễu RSSI) ---
#define RSSI_FILTER_SIZE    5   // Số mẫu để tính trung bình trượt

// LED pins
#define PIN_RGB   48
#define PIN_LED    2

// ====== BIẾN TOÀN CỤC ======
BLEScan *pBLEScan = nullptr;

// Bộ lọc trung bình trượt
int rssiBuffer[RSSI_FILTER_SIZE];
int rssiIndex = 0;
int rssiCount = 0;   // Số mẫu đã thu (tối đa = RSSI_FILTER_SIZE)
bool deviceFound = false;

// ====== HÀM TÍNH TOÁN ======

// Thêm RSSI vào bộ lọc
void addRssiSample(int rssi) {
  rssiBuffer[rssiIndex] = rssi;
  rssiIndex = (rssiIndex + 1) % RSSI_FILTER_SIZE;
  if (rssiCount < RSSI_FILTER_SIZE) {
    rssiCount++;
  }
}

// Tính RSSI trung bình
float getFilteredRssi() {
  if (rssiCount == 0) return -100.0;
  float sum = 0;
  for (int i = 0; i < rssiCount; i++) {
    sum += rssiBuffer[i];
  }
  return sum / rssiCount;
}

// Tính khoảng cách từ RSSI (mét)
//   d = 10 ^ ((RSSI_ref - RSSI) / (10 * n))
float rssiToDistance(float rssi) {
  if (rssi >= 0) return -1.0;  // RSSI không hợp lệ
  float exponent = (float)(RSSI_REF_1M - rssi) / (10.0 * PATH_LOSS_N);
  return pow(10.0, exponent);
}

// ====== CALLBACK KHI TÌM THẤY THIẾT BỊ ======
class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) override {
    // Kiểm tra tên thiết bị
    if (advertisedDevice.haveName() &&
        advertisedDevice.getName() == TARGET_DEVICE_NAME) {

      int rssiRaw = advertisedDevice.getRSSI();

      // Thêm vào bộ lọc
      addRssiSample(rssiRaw);

      float rssiFiltered = getFilteredRssi();
      float distance     = rssiToDistance(rssiFiltered);

      // In kết quả
      Serial.println("--------------------------------------------");
      Serial.printf("  Device  : %s\n", advertisedDevice.getName().c_str());
      Serial.printf("  Address : %s\n", advertisedDevice.getAddress().toString().c_str());
      Serial.printf("  RSSI    : %d dBm (raw) | %.1f dBm (filtered)\n",
                     rssiRaw, rssiFiltered);
      Serial.printf("  Distance: %.2f m\n", distance);
      Serial.println("--------------------------------------------");

      // Nháy LED xanh khi tìm thấy
      neopixelWrite(PIN_RGB, 0, 100, 0);
      digitalWrite(PIN_LED, HIGH);
      deviceFound = true;
    }
  }
};

// ====== SETUP ======
void setup() {
  Serial.begin(115200);

  // LED
  pinMode(PIN_LED, OUTPUT);
  neopixelWrite(PIN_RGB, 0, 0, 0);
  digitalWrite(PIN_LED, LOW);

  // Nháy LED vàng = đang khởi tạo
  neopixelWrite(PIN_RGB, 80, 80, 0);

  // UART qua CH343 — sẵn sàng ngay, chỉ cần delay ngắn
  delay(500);

  Serial.println();
  Serial.println();
  Serial.println("*****************************");
  Serial.println("*   BLE RECEIVER (RX)       *");
  Serial.println("*****************************");
  Serial.flush();

  Serial.printf("Target Device : %s\n", TARGET_DEVICE_NAME);
  Serial.printf("RSSI ref @1m  : %d dBm\n", RSSI_REF_1M);
  Serial.printf("Path-loss (n) : %.1f\n", PATH_LOSS_N);
  Serial.printf("Filter size   : %d samples\n", RSSI_FILTER_SIZE);
  Serial.printf("Scan duration : %d s\n", SCAN_DURATION);
  Serial.flush();

  // Khởi tạo bộ lọc
  memset(rssiBuffer, 0, sizeof(rssiBuffer));

  // --- Khởi tạo BLE Scanner ---
  Serial.println("[BLE] Initializing scanner...");
  Serial.flush();
  BLEDevice::init("BLE-RX-01");
  Serial.println("[BLE] Init done.");
  Serial.flush();

  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true);    // Active scan để lấy thêm thông tin
  pBLEScan->setInterval(100);       // Khoảng cách giữa các scan window (ms)
  pBLEScan->setWindow(99);          // Thời gian scan trong mỗi interval (ms)

  Serial.println("[BLE] Scanner READY!");
  Serial.println(">>> Scanning for BLE-TX-01... <<<");
  Serial.println();
  Serial.flush();

  // LED xanh dương = đang scan
  neopixelWrite(PIN_RGB, 0, 0, 80);
  digitalWrite(PIN_LED, HIGH);
}

// ====== LOOP ======
static uint32_t scanCount = 0;

void loop() {
  deviceFound = false;
  scanCount++;

  // LED xanh dương = đang scan
  neopixelWrite(PIN_RGB, 0, 0, 80);

  Serial.printf("\n[SCAN #%u] Scanning %d seconds...\n", scanCount, SCAN_DURATION);
  Serial.flush();

  // Thực hiện scan
  BLEScanResults foundDevices = pBLEScan->start(SCAN_DURATION, false);

  int totalFound = foundDevices.getCount();

  if (!deviceFound) {
    // Không tìm thấy → LED đỏ
    neopixelWrite(PIN_RGB, 80, 0, 0);
    Serial.printf("[SCAN #%u] Target NOT found. Total BLE devices: %d\n",
                  scanCount, totalFound);
  } else {
    Serial.printf("[SCAN #%u] Target FOUND! Total BLE devices: %d\n",
                  scanCount, totalFound);
  }
  Serial.flush();

  // Xóa kết quả scan cũ để giải phóng bộ nhớ
  pBLEScan->clearResults();

  // Tắt LED sau khi xử lý
  delay(200);
  neopixelWrite(PIN_RGB, 0, 0, 0);
  digitalWrite(PIN_LED, LOW);
  delay(100);
}