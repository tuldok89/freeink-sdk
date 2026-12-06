#pragma once

#include <cstdint>
#include <vector>

#define MSBFIRST 1
#define SPI_MODE0 0

struct SPISettings {
  SPISettings(uint32_t = 0, int = 0, int = 0) {}
};

class SPIClass {
 public:
  struct Transaction {
    std::vector<uint16_t> words;
    std::vector<uint8_t> bytes;
  };

  void begin(int, int, int, int) {}
  void beginTransaction(SPISettings) {
    transactions.emplace_back();
    current = &transactions.back();
  }
  void endTransaction() { current = nullptr; }
  uint16_t transfer16(uint16_t word) {
    if (current) current->words.push_back(word);
    return 0;
  }
  void writeBytes(const uint8_t* bytes, uint16_t size) {
    if (current) current->bytes.insert(current->bytes.end(), bytes, bytes + size);
  }
  void clear() {
    transactions.clear();
    current = nullptr;
  }

  std::vector<Transaction> transactions;

 private:
  Transaction* current = nullptr;
};

inline SPIClass SPI;
