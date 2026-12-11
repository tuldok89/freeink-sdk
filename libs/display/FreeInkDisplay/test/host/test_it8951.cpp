#include "driver/It8951Driver.h"

#include <BoardConfig.h>
#include <cassert>
#include <cstdint>
#include <esp_heap_caps.h>
#include <vector>

namespace freeink {
EpdBus::~EpdBus() {}
}

namespace {
constexpr uint16_t PRE_CMD = 0x6000;
constexpr uint16_t PRE_WR = 0x0000;
constexpr uint16_t CMD_DPY_AREA = 0x0034;

std::vector<uint16_t> displayModes() {
  std::vector<uint16_t> modes;
  for (size_t i = 0; i + 5 < SPI.transactions.size(); ++i) {
    const auto& transaction = SPI.transactions[i];
    if (transaction.words.size() == 2 && transaction.words[0] == PRE_CMD && transaction.words[1] == CMD_DPY_AREA) {
      const auto& mode = SPI.transactions[i + 5];
      assert(mode.words.size() == 2 && mode.words[0] == PRE_WR);
      modes.push_back(mode.words[1]);
    }
  }
  return modes;
}

const std::vector<uint8_t>& imageBytes() {
  for (const auto& transaction : SPI.transactions) {
    if (!transaction.bytes.empty()) return transaction.bytes;
  }
  assert(false);
  return SPI.transactions.front().bytes;
}

uint8_t refGray4(uint8_t baseByte, uint8_t lsbByte, uint8_t msbByte, uint8_t mask) {
  if (baseByte & mask) return 0xFu;
  const bool l = (lsbByte & mask) != 0;
  const bool m = (msbByte & mask) != 0;
  if (m && l) return 0x5u;
  if (m) return 0xAu;
  if (l) return 0x5u;
  return 0x0u;
}

void assertBwExpanded(const uint8_t* bw, const std::vector<uint8_t>& bytes) {
  assert(bytes.size() == 16);
  for (int xb = 0; xb < 4; ++xb) {
    const uint8_t b = bw[xb];
    for (int p = 0; p < 4; ++p) {
      const uint8_t hiMask = static_cast<uint8_t>(0x80u >> (p * 2));
      const uint8_t loMask = static_cast<uint8_t>(0x40u >> (p * 2));
      const uint8_t expected = static_cast<uint8_t>(((b & hiMask) ? 0xF0u : 0x00u) | ((b & loMask) ? 0x0Fu : 0x00u));
      assert(bytes[xb * 4 + p] == expected);
    }
  }
}

void assertGrayExpanded(const uint8_t* bw, const uint8_t* lsb, const uint8_t* msb, const std::vector<uint8_t>& bytes) {
  assert(bytes.size() == 16);
  for (int xb = 0; xb < 4; ++xb) {
    const uint8_t bb = bw[xb];
    const uint8_t lb = lsb[xb];
    const uint8_t mb = msb[xb];
    const uint8_t expected[4] = {
        static_cast<uint8_t>((refGray4(bb, lb, mb, 0x80) << 4) | refGray4(bb, lb, mb, 0x40)),
        static_cast<uint8_t>((refGray4(bb, lb, mb, 0x20) << 4) | refGray4(bb, lb, mb, 0x10)),
        static_cast<uint8_t>((refGray4(bb, lb, mb, 0x08) << 4) | refGray4(bb, lb, mb, 0x04)),
        static_cast<uint8_t>((refGray4(bb, lb, mb, 0x02) << 4) | refGray4(bb, lb, mb, 0x01)),
    };
    for (int p = 0; p < 4; ++p) {
      assert(bytes[xb * 4 + p] == expected[p]);
    }
  }
}
}  // namespace

int main() {
  const freeink::It8951Config& config = freeink::it8951DefaultConfig();
  freeink::It8951Driver driver(config);
  freeink::EpdBus bus;
  driver.begin(bus);

  // Verify loadImageFull() 1bpp -> 4bpp expansion on 0xFF, 0x00, and mixed bytes.
  {
    const uint8_t bwFull[4] = {0xFF, 0x00, 0xA5, 0x5A};
    SPI.clear();
    driver.display(bus, bwFull, nullptr, freeink::RefreshMode::Fast, false);
    const auto modes = displayModes();
    assert(modes.size() == 1);
    assert(modes.front() == config.fullMode);  // first paint promotes to GC16
    assertBwExpanded(bwFull, imageBytes());
  }

  // Verify loadImageGray() 4bpp LUT packing across all 8 (base, lsb, msb) states and bit positions.
  {
    const uint8_t testBw[2][4] = {
        {0xFF, 0x00, 0xF0, 0x0F},
        {0x87, 0x00, 0x55, 0xAA},
    };
    const uint8_t testLsb[2][4] = {
        {0xAA, 0x00, 0xCC, 0x33},
        {0x5A, 0xF0, 0x3C, 0x69},
    };
    const uint8_t testMsb[2][4] = {
        {0x55, 0x00, 0xAA, 0x55},
        {0x3C, 0xCC, 0xF0, 0x1E},
    };

    for (int pass = 0; pass < 2; ++pass) {
      SPI.clear();
      driver.display(bus, testBw[pass], nullptr, freeink::RefreshMode::Fast, false);
      SPI.clear();
      driver.copyGrayscaleLsb(bus, testLsb[pass]);
      driver.copyGrayscaleMsb(bus, testMsb[pass]);
      driver.displayGray(bus, testBw[pass], false, nullptr, false);
      const auto modes = displayModes();
      assert(modes.size() == 1);
      assert(modes.front() == config.grayMode);
      assertGrayExpanded(testBw[pass], testLsb[pass], testMsb[pass], imageBytes());
      driver.cleanupGrayscaleBuffers(bus, testBw[pass]);
    }
  }

  // Verify writeGrayscalePlaneStrip() matches full-plane copy.
  {
    const uint8_t bwStrip[4] = {0xF0, 0x0F, 0x33, 0xCC};
    const uint8_t lsbStrip[4] = {0xAA, 0x55, 0x0F, 0xF0};
    const uint8_t msbStrip[4] = {0x5A, 0xA5, 0xCC, 0x33};
    SPI.clear();
    driver.display(bus, bwStrip, nullptr, freeink::RefreshMode::Fast, false);
    SPI.clear();
    driver.writeGrayscalePlaneStrip(bus, freeink::GrayPlane::Lsb, lsbStrip, 0, 1);
    driver.writeGrayscalePlaneStrip(bus, freeink::GrayPlane::Lsb, lsbStrip + 2, 1, 1);
    driver.writeGrayscalePlaneStrip(bus, freeink::GrayPlane::Msb, msbStrip, 0, 1);
    driver.writeGrayscalePlaneStrip(bus, freeink::GrayPlane::Msb, msbStrip + 2, 1, 1);
    driver.displayGray(bus, bwStrip, false, nullptr, false);
    assertGrayExpanded(bwStrip, lsbStrip, msbStrip, imageBytes());
  }

  // Verify !haveGray fallback when PSRAM grayscale plane allocation fails.
  {
    heapCapsAllocationCount = 0;
    heapCapsFailAt = 1;  // fail _gLsb allocation
    freeink::It8951Driver driverWithoutGray(config);
    driverWithoutGray.begin(bus);
    heapCapsFailAt = -1;

    const uint8_t bwFallback[4] = {0xFF, 0x00, 0x3C, 0xC3};
    SPI.clear();
    driverWithoutGray.display(bus, bwFallback, nullptr, freeink::RefreshMode::Fast, false);
    SPI.clear();
    driverWithoutGray.copyGrayscaleLsb(bus, bwFallback);
    driverWithoutGray.copyGrayscaleMsb(bus, bwFallback);
    driverWithoutGray.displayGray(bus, bwFallback, false, nullptr, false);
    assertBwExpanded(bwFallback, imageBytes());
  }

  // Verify 960-px row capacity and maxXb clamping on wider geometries.
  {
    const auto savedProfile = BoardConfig::ACTIVE;
    for (const uint16_t width : {uint16_t{960}, uint16_t{1024}}) {
      BoardConfig::ACTIVE.displayWidth = width;
      BoardConfig::ACTIVE.displayHeight = 2;
      freeink::It8951Driver wideDriver(config);
      wideDriver.begin(bus);
      const uint16_t wb = width / 8;
      std::vector<uint8_t> bwWide(static_cast<size_t>(wb) * 2, 0xA5u);
      std::vector<uint8_t> lsbWide(static_cast<size_t>(wb) * 2, 0x3Cu);
      std::vector<uint8_t> msbWide(static_cast<size_t>(wb) * 2, 0x5Au);

      SPI.clear();
      wideDriver.display(bus, bwWide.data(), nullptr, freeink::RefreshMode::Fast, false);
      assert(imageBytes().size() == 2u * 480u);  // 2 rows clamped to sRowBuf (480 B/row)

      SPI.clear();
      wideDriver.copyGrayscaleLsb(bus, lsbWide.data());
      wideDriver.copyGrayscaleMsb(bus, msbWide.data());
      wideDriver.displayGray(bus, bwWide.data(), false, nullptr, false);
      assert(imageBytes().size() == 2u * 480u);
    }
    BoardConfig::ACTIVE = savedProfile;
  }

  return 0;
}
