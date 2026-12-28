#include "ft813.h"
#include <string.h>
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "eve.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pins.h"
namespace {
// レジスタの番地はFT81xのヘッダーより
enum : uint32_t {
  REG_ID = 0x302000, REG_HCYCLE = 0x30202C, REG_HOFFSET = 0x302030, REG_HSIZE = 0x302034, REG_HSYNC0 = 0x302038, REG_HSYNC1 = 0x30203C,
  REG_VCYCLE = 0x302040, REG_VOFFSET = 0x302044, REG_VSIZE = 0x302048, REG_VSYNC0 = 0x30204C, REG_VSYNC1 = 0x302050, REG_DLSWAP = 0x302054,
  REG_DITHER = 0x302060, REG_SWIZZLE = 0x302064, REG_CSPREAD = 0x302068, REG_PCLK_POL = 0x30206C, REG_PCLK = 0x302070,
  REG_GPIOX_DIR = 0x302098, REG_GPIOX = 0x30209C, REG_PWM_HZ = 0x3020D0, REG_PWM_DUTY = 0x3020D4,
};
constexpr size_t kChunk = 4092;
uint8_t* dma;                                       // SPIのDMAが読めるメモリ
}  // namespace
void Ft813::clock(int hz) {
  if (dev_) spi_bus_remove_device(dev_);
  spi_device_interface_config_t d = {};
  d.mode = 0;
  d.clock_speed_hz = hz;
  d.spics_io_num = PIN_CS;
  d.queue_size = 1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &d, &dev_));
}
void Ft813::host_cmd(uint8_t c) {
  dma[0] = c; dma[1] = dma[2] = 0;
  spi_transaction_t t = {};
  t.length = 24;
  t.tx_buffer = dma;
  ESP_ERROR_CHECK(spi_device_polling_transmit(dev_, &t));
}
void Ft813::write(uint32_t addr, const void* data, size_t len) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  while (len) {
    const size_t n = len > kChunk - 4 ? kChunk - 4 : len;
    dma[0] = 0x80 | (addr >> 16 & 0x3F); dma[1] = addr >> 8 & 0xFF; dma[2] = addr & 0xFF;   // 先頭2ビット10=書き込み
    memcpy(dma + 3, p, n);
    spi_transaction_t t = {};
    t.length = (n + 3) * 8;
    t.tx_buffer = dma;
    ESP_ERROR_CHECK(spi_device_polling_transmit(dev_, &t));
    addr += n; p += n; len -= n;
  }
}
uint32_t Ft813::rd32(uint32_t addr) {
  uint8_t tx[8] = {uint8_t(addr >> 16 & 0x3F), uint8_t(addr >> 8), uint8_t(addr)}, rx[8] = {};   // 番地3 + ダミー1 + データ4
  spi_transaction_t t = {};
  t.length = 64;
  t.tx_buffer = tx;
  t.rx_buffer = rx;
  ESP_ERROR_CHECK(spi_device_polling_transmit(dev_, &t));
  return uint32_t(rx[4]) | uint32_t(rx[5]) << 8 | uint32_t(rx[6]) << 16 | uint32_t(rx[7]) << 24;
}
bool Ft813::begin() {
  dma = static_cast<uint8_t*>(heap_caps_malloc(kChunk, MALLOC_CAP_DMA));
  if (!dma) return false;
  gpio_set_direction(PIN_PD, GPIO_MODE_OUTPUT);
  spi_bus_config_t b = {};
  b.sclk_io_num = PIN_SCK; b.mosi_io_num = PIN_MOSI; b.miso_io_num = PIN_MISO;
  b.quadwp_io_num = b.quadhd_io_num = -1;
  b.max_transfer_sz = kChunk;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &b, SPI_DMA_CH_AUTO));
  clock(8000000);                                   // 起動が終わるまでは11MHz未満
  gpio_set_level(PIN_PD, 0); vTaskDelay(pdMS_TO_TICKS(20));
  gpio_set_level(PIN_PD, 1); vTaskDelay(pdMS_TO_TICKS(20));
  host_cmd(0x44);                                   // CLKEXT: 基板の水晶を使う。水晶がない版なら0x48（CLKINT）。要確認
  host_cmd(0x00);                                   // ACTIVE
  vTaskDelay(pdMS_TO_TICKS(300));
  int tries = 0;
  while ((rd32(REG_ID) & 0xFF) != 0x7C) { if (++tries > 50) return false; vTaskDelay(pdMS_TO_TICKS(10)); }
  // Newhavenの仕様書の推奨値
  static const uint32_t init[][2] = {
      {REG_HCYCLE, 928}, {REG_HOFFSET, 88}, {REG_HSYNC0, 0}, {REG_HSYNC1, 48}, {REG_VCYCLE, 525}, {REG_VOFFSET, 32}, {REG_VSYNC0, 0},
      {REG_VSYNC1, 3}, {REG_SWIZZLE, 0}, {REG_PCLK_POL, 0}, {REG_CSPREAD, 0}, {REG_DITHER, 1}, {REG_HSIZE, 800}, {REG_VSIZE, 480}, {REG_PWM_HZ, 1000}, {REG_PWM_DUTY, 0}};
  for (const auto& r : init) wr32(r[0], r[1]);
  const uint32_t black[] = {eve::CLEAR_COLOR(0), eve::CLEAR_ALL(), eve::DISPLAY()};
  show(black, 3);
  wr32(REG_GPIOX_DIR, rd32(REG_GPIOX_DIR) | 0x8000);   // DISP端子
  wr32(REG_GPIOX, rd32(REG_GPIOX) | 0x8000);
  wr32(REG_PCLK, 2);                                // 60MHz / 2。ここから画が出る
  clock(20000000);                                  // 上限は30MHz。配線が長いので控えめに
  return true;
}
void Ft813::show(const uint32_t* dl, int n) {
  for (int i = 0; i < 20 && rd32(REG_DLSWAP); i++) vTaskDelay(1);   // 前の切り替えが済むまで
  write(eve::RAM_DL, dl, size_t(n) * 4);
  wr32(REG_DLSWAP, 2);
}
void Ft813::backlight(int d) { if (d != duty_) { duty_ = d; wr32(REG_PWM_DUTY, uint32_t(d)); } }
