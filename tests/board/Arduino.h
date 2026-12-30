#pragma once
#include <cstdio>
#include <cstdint>
inline struct TestSerial {
    void begin(unsigned) {}
    int available();
    int read();
    void println(const char *s) { std::puts(s); }
    template<class... Args>
    void printf(const char *fmt, Args... args) { std::printf(fmt, args...); }
} Serial;
void delay(unsigned);
