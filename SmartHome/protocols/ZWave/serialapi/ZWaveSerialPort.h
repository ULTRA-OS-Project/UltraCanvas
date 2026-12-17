// protocols/ZWave/serialapi/ZWaveSerialPort.h
// A raw serial port at 115200 8N1: the line a Z-Wave controller stick talks
// on. termios on Linux and macOS, the Win32 comm API on Windows.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

class SerialPort {
public:
    SerialPort() = default;
    ~SerialPort();
    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    // Opens the port exclusively, so another backend probing the same stick
    // (Zigbee looks at the same USB serial devices) is refused rather than
    // talking over this one. `path` is UTF-8: /dev/ttyACM0, COM3.
    bool Open(const std::string& path, int baudRate, std::string& error);
    void Close();
    bool IsOpen() const;

    bool Write(const uint8_t* bytes, size_t count);
    // Waits up to timeoutMs for at least one byte. The number read, 0 on a
    // timeout, -1 when the port has gone (a stick pulled out).
    int Read(uint8_t* buffer, size_t capacity, int timeoutMs);
    // Throws away anything received and not yet read.
    void Flush();

    // The serial ports worth asking, most likely first: on Linux the
    // /dev/serial/by-id names (stable across replugging) with their
    // ttyUSB/ttyACM targets folded in, on macOS /dev/cu.usb*, on Windows
    // every COM port the system lists.
    static std::vector<std::string> ListCandidates();

private:
#ifdef _WIN32
    void* handle = nullptr;   // HANDLE
#else
    int fd = -1;
#endif
};

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
