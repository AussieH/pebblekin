#pragma once
struct SPISettings { SPISettings(int, int, int) {} };
struct FakeSPI { void begin(int, int, int, int) {} void end() {} void beginTransaction(SPISettings) {} void endTransaction() {} int transfer(int) { return 0; } };
extern FakeSPI SPI;
