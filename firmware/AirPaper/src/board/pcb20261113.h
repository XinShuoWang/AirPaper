#pragma once
#include "driver/gpio.h"
#include "driver/spi_master.h"

namespace airpaper::pcb20261113 {
// SR-EPD37 six-color frame board PCB20261113. GPIO18 only drives a switch.
constexpr auto Din = GPIO_NUM_7, Clk = GPIO_NUM_6, Cs = GPIO_NUM_5;
constexpr auto Dc = GPIO_NUM_16, Rst = GPIO_NUM_15, Busy = GPIO_NUM_4;
constexpr auto CsS = GPIO_NUM_17, PwrN = GPIO_NUM_18;
constexpr auto Host = SPI2_HOST;
constexpr int Mode = 0;
constexpr int ClockHz = 2000000;
constexpr int PowerSettlingMs = 150;
} // namespace airpaper::pcb20261113
