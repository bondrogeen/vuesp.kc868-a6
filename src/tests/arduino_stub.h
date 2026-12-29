#ifndef ARDUINO_STUB_H
#define ARDUINO_STUB_H

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <string>

typedef uint8_t byte;

extern uint32_t stub_string_constructions;

// Minimal Arduino String replacement for host-side unit tests.
class String {
public:
    String() { stub_string_constructions++; }
    String(const char* value) : _value(value ? value : "") {
        stub_string_constructions++;
    }

    void reserve(size_t capacity) { _value.reserve(capacity); }
    size_t length() const { return _value.size(); }
    const char* c_str() const { return _value.c_str(); }

    String& operator+=(char value) {
        _value.push_back(value);
        return *this;
    }

    String& operator+=(const char* value) {
        if (value) _value += value;
        return *this;
    }

    bool operator==(const String& other) const { return _value == other._value; }
    bool operator==(const char* other) const {
        return _value == (other ? other : "");
    }

private:
    std::string _value;
};

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define PORT_TYPE_DIGITAL 0
#define PORT_TYPE_PWM 1

extern uint32_t stub_millis;
extern uint32_t stub_micros_offset;
extern uint32_t stub_free_heap;
extern uint32_t stub_esp_restart_count;

inline uint32_t millis() { return stub_millis; }
inline uint32_t micros() { return stub_millis * 1000 + stub_micros_offset; }
inline void delay(uint32_t ms) { stub_millis += ms; }

inline long random(long max) { return rand() % max; }
inline long random(long min, long max) { return min + rand() % (max - min); }

inline int analogRead(uint8_t pin) { (void)pin; return 0; }

class StubSerial {
public:
    void begin(unsigned long) {}
    void print(const char*) {}
    void print(int) {}
    void print(unsigned int) {}
    void print(long) {}
    void print(unsigned long) {}
    void print(double) {}
    void println(const char*) {}
    void println(int) {}
    void println(unsigned int) {}
    void println(long) {}
    void println(unsigned long) {}
    void println(double) {}
    void println() {}
    void printf(const char*, ...) {}
};

extern StubSerial Serial;

class StubEsp {
public:
    uint32_t getFreeHeap() const { return stub_free_heap; }
    void restart() { stub_esp_restart_count++; }
};

extern StubEsp ESP;

#endif