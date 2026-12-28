// XIAO ESP32C3 を「スマホ(Bluetooth) ⇔ CDI」と「スマホ ⇔ メーター」の橋渡しにする。
// 橋渡しの見本。走行ログの入った本番用は ns1-diy-cdi の software/bridge/ns1_ble_bridge。ここではメーター宛ての行だけを別の線へ分ける。
// Arduino IDE: ボード「XIAO_ESP32C3」（esp32 by Espressif 3.x）。付属アンテナを必ず付ける。
// 配線:
//   CDI基板   TX(3.3Vに落とした側) → D7(RX)、D6(TX) → CDIのRX、5V、GND  （前と同じ）
//   メーター  D4(TX) → 1kΩ → メーターの受信、 メーターの送信 → 1kΩ → D5(RX)、GND共通
// 注意: 2026-12-29の時点で、まだコンパイルも実機確認もしていない（行の仕分け router.h だけはPCでテスト済み）。
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <freertos/stream_buffer.h>
#include "router.h"

#define SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define RXC "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"   // スマホ → XIAO
#define TXC "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"   // XIAO → スマホ

static HardwareSerial Meter(0);                      // CDIがSerial1なので、メーターはもう1つのUART（USBのSerialとは別）
static BLECharacteristic* tx;
static StreamBufferHandle_t phone;                   // Bluetoothの処理から受け取る箱。線への書き込みは全部loop()でやり、行が混ざらないようにする
static volatile bool linked = false, fresh = false;

class Link : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { fresh = true; linked = true; }
  void onDisconnect(BLEServer* s) override { linked = false; s->startAdvertising(); }
};
class FromPhone : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    auto v = c->getValue();
    if (v.length()) xStreamBufferSend(phone, v.c_str(), v.length(), 0);
  }
};
static void notify(const char* p, int n) {           // 20バイトずつ
  for (int i = 0; linked && i < n; i += 20) { tx->setValue((uint8_t*)p + i, n - i < 20 ? n - i : 20); tx->notify(); delay(3); }
}

void setup() {
  phone = xStreamBufferCreate(1024, 1);
  Serial1.setRxBufferSize(2048);
  Serial1.begin(38400, SERIAL_8N1, D7, D6);
  Meter.setRxBufferSize(1024);
  Meter.setTxBufferSize(1024);                       // メーターがいなくても、CDI側を待たせない
  Meter.begin(38400, SERIAL_8N1, D5, D4);
  BLEDevice::init("NS1-CDI");
  BLEServer* s = BLEDevice::createServer();
  s->setCallbacks(new Link());
  BLEService* v = s->createService(SVC);
  tx = v->createCharacteristic(TXC, BLECharacteristic::PROPERTY_NOTIFY);
  tx->addDescriptor(new BLE2902());
  BLECharacteristic* rx = v->createCharacteristic(RXC, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new FromPhone());
  v->start();
  BLEDevice::getAdvertising()->addServiceUUID(SVC);
  BLEDevice::getAdvertising()->setScanResponse(true);
  BLEDevice::startAdvertising();
}

void loop() {
  static LineSplit fromPhone, fromCdi, fromMeter;
  int n;
  if (fresh) { fresh = false; xStreamBufferReset(phone); fromPhone.clear(); }
  char c;
  while (xStreamBufferReceive(phone, &c, 1, 0) == 1)
    if ((n = fromPhone.feed(c))) (to_meter(fromPhone.buf()) ? (Print&)Meter : (Print&)Serial1).write((const uint8_t*)fromPhone.buf(), n);
  while (Serial1.available())
    if ((n = fromCdi.feed((char)Serial1.read()))) {
      if (is_cdi_report(fromCdi.buf()) && Meter.availableForWrite() >= n) Meter.write((const uint8_t*)fromCdi.buf(), n);
      notify(fromCdi.buf(), n);
    }
  while (Meter.available())
    if ((n = fromMeter.feed((char)Meter.read())) && to_meter(fromMeter.buf())) { notify(fromMeter.buf(), n); break; }
  delay(1);
}
