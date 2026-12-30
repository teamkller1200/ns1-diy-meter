// ESP32-S3での入り口。【実機では一度も動かしていない】
#include <math.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "font_data.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ft813.h"
#include "meter.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "pins.h"
#include "scene.h"
using namespace ns1;
static PulseQueue tach, wheel;
// 割り込みでは時刻を取って積むだけ。計算は画面のループでやる。
// オドをフラッシュに書いている間も止まらないよう、割り込みの中身はIRAMに置く
static void IRAM_ATTR on_pulse(void* q) { static_cast<PulseQueue*>(q)->push((uint64_t)esp_timer_get_time()); }
// 水温・電圧・気温はまだ回路が決まっていない。NaNを返すと画面は「--」になる。時計はスマホがつながると合う
static Inputs read_inputs() {
  Inputs in = {NAN, NAN, NAN, NAN, -1, Dim::Auto, Layout::Ride};
  in.turn_l = !gpio_get_level(PIN_TURN_L); in.turn_r = !gpio_get_level(PIN_TURN_R); in.beam = !gpio_get_level(PIN_BEAM);
  in.neutral = !gpio_get_level(PIN_NEUTRAL); in.oil_low = !gpio_get_level(PIN_OIL);
  in.button = !gpio_get_level(PIN_BUTTON);
  return in;
}

static void uart_open(uart_port_t u, int txp, int rxp, gpio_pull_mode_t pull) {
  uart_config_t c = {};
  c.baud_rate = 38400;
  c.data_bits = UART_DATA_8_BITS; c.parity = UART_PARITY_DISABLE; c.stop_bits = UART_STOP_BITS_1;
  c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE; c.source_clk = UART_SCLK_DEFAULT;
  ESP_ERROR_CHECK(uart_driver_install(u, 2048, 2048, 0, nullptr, 0));
  ESP_ERROR_CHECK(uart_param_config(u, &c));
  ESP_ERROR_CHECK(uart_set_pin(u, txp, rxp, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
  gpio_set_pull_mode((gpio_num_t)rxp, pull);
}

extern "C" void app_main() {
  static Meter meter;
  static DisplayList dl;
  static Ft813 lcd;
  // 保存しておいたオドと設定を読む。NVSは、書いている途中で電源が落ちても前の値が残る作り
  static Saved mem;
  esp_err_t e = nvs_flash_init();
  if (e != ESP_OK) ESP_LOGE("ns1", "NVSを開けません（%d）。オドは保存されません", (int)e);   // 消すとオドも消えるので、勝手に初期化しない
  nvs_handle_t nvs = 0;
  size_t len = sizeof mem;
  bool have = false;
  if (e == ESP_OK && nvs_open("ns1", NVS_READWRITE, &nvs) == ESP_OK) have = nvs_get_blob(nvs, "saved", &mem, &len) != ESP_ERR_NVS_NOT_FOUND;

  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << PIN_TACH | 1ULL << PIN_WHEEL;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;               // つながっていない時にごみを拾わない
  io.intr_type = GPIO_INTR_NEGEDGE;                 // 仮: 立ち下がり。波形を測ってから決める
  ESP_ERROR_CHECK(gpio_config(&io));
  ESP_ERROR_CHECK(gpio_install_isr_service(ESP_INTR_FLAG_IRAM));
  ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_TACH, on_pulse, &tach));
  ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_WHEEL, on_pulse, &wheel));
  io.pin_bit_mask = 1ULL << PIN_TURN_L | 1ULL << PIN_TURN_R | 1ULL << PIN_BEAM | 1ULL << PIN_NEUTRAL | 1ULL << PIN_OIL | 1ULL << PIN_BUTTON;
  io.intr_type = GPIO_INTR_DISABLE;
  ESP_ERROR_CHECK(gpio_config(&io));
  uart_open(UART_NUM_1, PIN_XIAO_TX, PIN_XIAO_RX, GPIO_PULLUP_ONLY);
  // CDIの線は基板に直列10kΩがあり、内蔵の引き上げを使うとLOWが高くなりすぎる。引き上げなしにして、外れた時の雑音はCRCで捨てる
  uart_open(UART_NUM_2, UART_PIN_NO_CHANGE, PIN_CDI_RX, GPIO_FLOATING);

  if (!lcd.begin()) { ESP_LOGE("ns1", "FT813が応答しません。配線・電源・CLKEXT/CLKINTを確認"); return; }
  lcd.write(eve::RAM_G, kFontBlob, kFontBlobSize);  // 字形は起動時に1回だけ送る
  meter.power_on((uint64_t)esp_timer_get_time(), have ? &mem : nullptr);   // 起動の動きは、液晶の準備ができてから始める
  uint64_t t;
  while (tach.pop(&t)) {}                           // 液晶の準備中にたまった分は捨てる
  while (wheel.pop(&t)) {}
  for (;;) {
    while (tach.pop(&t)) meter.rpm().on_pulse(t);
    while (wheel.pop(&t)) meter.motion().on_pulse(t);
    static uint8_t b[256];
    for (int n; (n = uart_read_bytes(UART_NUM_1, b, sizeof b, 0)) > 0;) for (int i = 0; i < n; i++) meter.rx(b[i]);
    for (int n; (n = uart_read_bytes(UART_NUM_2, b, sizeof b, 0)) > 0;) for (int i = 0; i < n; i++) meter.rx_cdi(b[i]);
    const View& v = meter.update((uint64_t)esp_timer_get_time(), read_inputs());
    int n = 0;
    for (int c; n < (int)sizeof b && (c = meter.tx()) >= 0;) b[n++] = (uint8_t)c;
    if (n) uart_write_bytes(UART_NUM_1, b, (size_t)n);
    draw_scene(v, dl);
    lcd.show(dl.cmd, dl.n);
    lcd.backlight(v.backlight);
    if (nvs && meter.take_save(&mem)) { if (nvs_set_blob(nvs, "saved", &mem, sizeof mem) != ESP_OK || nvs_commit(nvs) != ESP_OK) ESP_LOGE("ns1", "オドを保存できません"); }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
