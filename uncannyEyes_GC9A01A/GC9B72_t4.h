// GC9B72_t4.h -- minimal GC9B72 (360x360 round SPI TFT) driver for Teensy
// Contributed by Jamie Hall.
// Built for Uncanny Eyes: no framebuffer, the sketch renders horizontal
// strips and this class streams them out (DMA when available).
//
// Init register sequence: from xboot fb-gc9b72.c (MIT), as documented in
// github.com/guillermozuur-design/gc9b72 and MaliosDark/Arduino_GC9B72.
// Do NOT substitute a GC9A01 init -- the panel stays black/white.

#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <EventResponder.h>

#define GC9B72_WIDTH   360
#define GC9B72_HEIGHT  360

#define GC9B72_SLPOUT  0x11
#define GC9B72_INVOFF  0x20
#define GC9B72_INVON   0x21
#define GC9B72_DISPON  0x29
#define GC9B72_CASET   0x2A
#define GC9B72_RASET   0x2B
#define GC9B72_RAMWR   0x2C
#define GC9B72_MADCTL  0x36

#define GC9B72_MADCTL_MY  0x80
#define GC9B72_MADCTL_MX  0x40
#define GC9B72_MADCTL_MV  0x20
#define GC9B72_MADCTL_BGR 0x08

struct gc9b72_cmd_t {
  uint8_t cmd;
  uint8_t len;
  uint8_t data[32];
};

static const gc9b72_cmd_t gc9b72_init[] = {
  {0xFE, 0, {}},
  {0xEF, 0, {}},
  {0x80, 1, {0x19}},
  {0x82, 1, {0x09}},
  {0x83, 1, {0x03}},
  {0x88, 1, {0x00}},
  {0x89, 1, {0x38}},
  {0x8A, 1, {0x40}},
  {0x8B, 1, {0x0A}},
  {0x8C, 1, {0x00}},
  {0x81, 1, {0xFF}},
  {0x84, 1, {0xFF}},
  {0x85, 1, {0xFF}},
  {0x86, 1, {0xFF}},
  {0x87, 1, {0xFF}},
  {0x8E, 1, {0xFF}},
  {0x8F, 1, {0xFF}},
  {0x98, 1, {0x3E}},
  {0x99, 1, {0x3E}},
  {0x7D, 1, {0x72}},
  {0x70, 10, {0x02, 0x03, 0x03, 0x06, 0x03, 0x03, 0x09, 0x07, 0x09, 0x03}},
  {0x90, 4, {0x06, 0x06, 0x01, 0x01}},
  {0x93, 3, {0x02, 0xFF, 0x00}},
  {0xCB, 1, {0x02}},
  {0xFB, 2, {0x00, 0x00}},
  {0xF6, 1, {0xC0}},
  {0x6C, 7, {0x00, 0x00, 0x22, 0x00, 0xCC, 0x04, 0x58}},
  {0xAA, 2, {0x0B, 0x00}},
  {0xEC, 1, {0x07}},
  {0xF9, 1, {0x40}},
  {0xEB, 2, {0x01, 0x67}},
  {0x74, 6, {0x01, 0x60, 0x00, 0x00, 0x00, 0x00}},
  {0xB5, 3, {0x14, 0x14, 0x14}},
  {0x6E, 32, {0x0B, 0x0B, 0x09, 0x09, 0x13, 0x13, 0x11, 0x11,
              0x16, 0x15, 0x01, 0x04, 0x00, 0x0D, 0x1D, 0x00,
              0x00, 0x1D, 0x0D, 0x00, 0x04, 0x08, 0x15, 0x16,
              0x12, 0x12, 0x14, 0x14, 0x0A, 0x0A, 0x0C, 0x0C}},
  {0x60, 4, {0x38, 0x1C, 0x13, 0x56}},
  {0x61, 4, {0xF8, 0x0A, 0x13, 0x56}},
  {0x62, 4, {0xF8, 0x0B, 0x13, 0x56}},
  {0x63, 4, {0x38, 0x1C, 0x13, 0x56}},
  {0x64, 6, {0x38, 0x20, 0x72, 0xF8, 0x13, 0x56}},
  {0x65, 6, {0x78, 0x1A, 0x70, 0x0B, 0x56, 0x13}},
  {0x66, 6, {0x38, 0x24, 0x72, 0xFC, 0x13, 0x56}},
  {0x68, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}},
  {0x69, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}},
  {0x6A, 2, {0x00, 0x00}},
  {0x3A, 1, {0x05}},               // COLMOD: RGB565
  {0x36, 1, {0x00}},               // MADCTL (re-set later by setRotation)
  {0x7C, 2, {0xB6, 0x29}},
  {0xAC, 1, {0x40}},
  {0xC3, 1, {0x1A}},
  {0xC4, 1, {0x24}},
  {0xC9, 1, {0x2F}},
  {0xF0, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}},   // gamma
  {0xF1, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}},
  {0xF2, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}},
  {0xF3, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}},
  {0xB4, 1, {0x0A}},
  {0x35, 1, {0x00}},               // TE on (pin unused, harmless)
  {0xFE, 0, {}},
  {0xEE, 0, {}},
};

class GC9B72_t4 {
public:
  GC9B72_t4(int8_t cs, int8_t dc, int8_t rst, int8_t mosi, int8_t sck)
    : _cs(cs), _dc(dc), _rst(rst), _mosi(mosi), _sck(sck) {}

  // Returns false if the MOSI/SCK pair isn't a hardware SPI port.
  bool begin(uint32_t spiHz, bool invert = false) {
    _spi = pickBus(_mosi, _sck);
    if (!_spi) return false;
    _settings = SPISettings(spiHz, MSBFIRST, SPI_MODE0);

    pinMode(_cs, OUTPUT); digitalWrite(_cs, HIGH);
    pinMode(_dc, OUTPUT); digitalWrite(_dc, HIGH);
    _spi->begin();

#if defined(USE_SPI_DMA) && defined(SPI_HAS_TRANSFER_ASYNC)
    _ev.setContext(this);
    _ev.attachImmediate(&GC9B72_t4::dmaDone);
#endif

    if (_rst >= 0) {
      pinMode(_rst, OUTPUT);
      digitalWrite(_rst, HIGH); delay(10);
      digitalWrite(_rst, LOW);  delay(10);
      digitalWrite(_rst, HIGH); delay(120);
    }

    // Init at a conservative clock, then run at spiHz.
    SPISettings slow(10000000, MSBFIRST, SPI_MODE0);
    for (size_t i = 0; i < sizeof(gc9b72_init) / sizeof(gc9b72_init[0]); i++) {
      sendCmd(slow, gc9b72_init[i].cmd, gc9b72_init[i].data, gc9b72_init[i].len);
    }
    sendCmd(slow, GC9B72_SLPOUT, nullptr, 0);
    delay(120);
    sendCmd(slow, invert ? GC9B72_INVON : GC9B72_INVOFF, nullptr, 0);
    sendCmd(slow, GC9B72_DISPON, nullptr, 0);
    delay(20);
    return true;
  }

  // r = 0..3, mirror flips X (for a left/right mirrored eye pair),
  // bgr swaps red/blue if your panel's colors come out wrong.
  void setRotation(uint8_t r, bool mirror = false, bool bgr = false) {
    static const uint8_t madctl[4] = {
      0x00,
      GC9B72_MADCTL_MV | GC9B72_MADCTL_MX,
      GC9B72_MADCTL_MX | GC9B72_MADCTL_MY,
      GC9B72_MADCTL_MV | GC9B72_MADCTL_MY
    };
    uint8_t m = madctl[r & 3];
    if (mirror) m ^= GC9B72_MADCTL_MX;
    if (bgr)    m |= GC9B72_MADCTL_BGR;
    sendCmd(_settings, GC9B72_MADCTL, &m, 1);
  }

  // Opens a full-screen write: CS stays low until endFrame().
  void beginFrame() {
    _spi->beginTransaction(_settings);
    digitalWrite(_cs, LOW);
    uint8_t w[4] = {0, 0, (uint8_t)((GC9B72_WIDTH - 1) >> 8), (uint8_t)((GC9B72_WIDTH - 1) & 0xFF)};
    uint8_t h[4] = {0, 0, (uint8_t)((GC9B72_HEIGHT - 1) >> 8), (uint8_t)((GC9B72_HEIGHT - 1) & 0xFF)};
    cmdInTxn(GC9B72_CASET, w, 4);
    cmdInTxn(GC9B72_RASET, h, 4);
    cmdInTxn(GC9B72_RAMWR, nullptr, 0);
    digitalWrite(_dc, HIGH);  // everything after RAMWR is pixel data
  }

  // Buffer must hold big-endian RGB565 and stay untouched until the NEXT
  // pushStrip()/endFrame() call returns (ping-pong two buffers).
  void pushStrip(const void *buf, size_t bytes) {
    waitIdle();
#if defined(USE_SPI_DMA) && defined(SPI_HAS_TRANSFER_ASYNC)
    _busy = true;
    if (!_spi->transfer(buf, nullptr, bytes, _ev)) {
      _busy = false;
      _spi->transfer(buf, nullptr, bytes);   // DMA refused -> blocking
    }
#else
    _spi->transfer(buf, nullptr, bytes);
#endif
  }

  void endFrame() {
    waitIdle();
    digitalWrite(_cs, HIGH);
    _spi->endTransaction();
  }

  void fillScreen(uint16_t color, uint16_t *scratch, uint16_t scratchLines) {
    uint16_t be = (color >> 8) | (color << 8);
    for (uint32_t i = 0; i < (uint32_t)scratchLines * GC9B72_WIDTH; i++) scratch[i] = be;
    beginFrame();
    for (uint16_t y = 0; y < GC9B72_HEIGHT; y += scratchLines) {
      uint16_t n = min((uint16_t)(GC9B72_HEIGHT - y), scratchLines);
      pushStrip(scratch, (size_t)n * GC9B72_WIDTH * 2);
    }
    endFrame();
  }

  uint16_t width()  const { return GC9B72_WIDTH; }
  uint16_t height() const { return GC9B72_HEIGHT; }

private:
  static SPIClass *pickBus(int8_t mosi, int8_t sck) {
    if (SPI.pinIsMOSI(mosi) && SPI.pinIsSCK(sck)) {
      SPI.setMOSI(mosi); SPI.setSCK(sck); return &SPI;
    }
#if defined(__IMXRT1062__) || defined(__MK64FX512__) || defined(__MK66FX1M0__)
    if (SPI1.pinIsMOSI(mosi) && SPI1.pinIsSCK(sck)) {
      SPI1.setMOSI(mosi); SPI1.setSCK(sck); return &SPI1;
    }
    if (SPI2.pinIsMOSI(mosi) && SPI2.pinIsSCK(sck)) {
      SPI2.setMOSI(mosi); SPI2.setSCK(sck); return &SPI2;
    }
#endif
    return nullptr;
  }

  // Standalone command with its own transaction.
  void sendCmd(const SPISettings &s, uint8_t cmd, const uint8_t *d, uint8_t n) {
    _spi->beginTransaction(s);
    digitalWrite(_cs, LOW);
    cmdInTxn(cmd, d, n);
    digitalWrite(_cs, HIGH);
    _spi->endTransaction();
  }

  void cmdInTxn(uint8_t cmd, const uint8_t *d, uint8_t n) {
    digitalWrite(_dc, LOW);
    _spi->transfer(cmd);
    if (n) {
      digitalWrite(_dc, HIGH);
      for (uint8_t i = 0; i < n; i++) _spi->transfer(d[i]);
    }
  }

  void waitIdle() {
#if defined(USE_SPI_DMA) && defined(SPI_HAS_TRANSFER_ASYNC)
    elapsedMicros t = 0;
    while (_busy) {
      if (t > 200000) {               // 200 ms -- something's wrong
        Serial.println("GC9B72: DMA timeout");
        _busy = false;
        break;
      }
    }
#endif
  }

#if defined(USE_SPI_DMA) && defined(SPI_HAS_TRANSFER_ASYNC)
  static void dmaDone(EventResponderRef r) {
    ((GC9B72_t4 *)r.getContext())->_busy = false;
  }
  EventResponder _ev;
#endif

  SPIClass   *_spi = nullptr;
  SPISettings _settings;
  int8_t _cs, _dc, _rst, _mosi, _sck;
  volatile bool _busy = false;
};
