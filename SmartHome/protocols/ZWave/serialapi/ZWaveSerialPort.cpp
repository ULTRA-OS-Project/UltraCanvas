// protocols/ZWave/serialapi/ZWaveSerialPort.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "ZWaveSerialPort.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <set>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

SerialPort::~SerialPort() {
    Close();
}

#ifdef _WIN32

namespace {
std::string LastWindowsError() {
    const DWORD code = GetLastError();
    return "Windows error " + std::to_string(static_cast<unsigned long>(code));
}
}  // namespace

bool SerialPort::Open(const std::string& path, int baudRate, std::string& error) {
    Close();
    // COM10 and above are only reachable through the device namespace, and
    // the short names work through it too.
    std::string device = path;
    if (device.rfind("\\\\.\\", 0) != 0) device = "\\\\.\\" + device;
    const std::wstring wide = UltraCanvas::PathFromUtf8(device).wstring();
    HANDLE h = CreateFileW(wide.c_str(), GENERIC_READ | GENERIC_WRITE, 0 /* exclusive */, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        error = "cannot open " + path + ": " + LastWindowsError();
        return false;
    }
    DCB dcb{};
    dcb.DCBlength = sizeof dcb;
    if (!GetCommState(h, &dcb)) {
        error = "cannot read the settings of " + path + ": " + LastWindowsError();
        CloseHandle(h);
        return false;
    }
    dcb.BaudRate = static_cast<DWORD>(baudRate);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(h, &dcb)) {
        error = "cannot set 115200 8N1 on " + path + ": " + LastWindowsError();
        CloseHandle(h);
        return false;
    }
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    handle = h;
    return true;
}

void SerialPort::Close() {
    if (handle) {
        CloseHandle(static_cast<HANDLE>(handle));
        handle = nullptr;
    }
}

bool SerialPort::IsOpen() const { return handle != nullptr; }

bool SerialPort::Write(const uint8_t* bytes, size_t count) {
    if (!handle) return false;
    size_t written = 0;
    while (written < count) {
        DWORD n = 0;
        if (!WriteFile(static_cast<HANDLE>(handle), bytes + written, static_cast<DWORD>(count - written), &n,
                       nullptr)) {
            return false;
        }
        written += n;
    }
    return true;
}

int SerialPort::Read(uint8_t* buffer, size_t capacity, int timeoutMs) {
    if (!handle) return -1;
    // MAXDWORD/MAXDWORD/constant: return as soon as anything has arrived,
    // or after the constant with nothing.
    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
    timeouts.ReadTotalTimeoutConstant = static_cast<DWORD>(std::max(1, timeoutMs));
    timeouts.WriteTotalTimeoutConstant = 1000;
    SetCommTimeouts(static_cast<HANDLE>(handle), &timeouts);
    DWORD n = 0;
    if (!ReadFile(static_cast<HANDLE>(handle), buffer, static_cast<DWORD>(capacity), &n, nullptr)) return -1;
    return static_cast<int>(n);
}

void SerialPort::Flush() {
    if (handle) PurgeComm(static_cast<HANDLE>(handle), PURGE_RXCLEAR);
}

std::vector<std::string> SerialPort::ListCandidates() {
    // HARDWARE\DEVICEMAP\SERIALCOMM holds one value per present COM port,
    // its data being the port's name.
    std::vector<std::string> ports;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return ports;
    }
    for (DWORD index = 0;; ++index) {
        wchar_t name[256];
        DWORD nameLength = 256;
        wchar_t data[64];
        DWORD dataBytes = sizeof data;
        DWORD type = 0;
        const LONG result = RegEnumValueW(key, index, name, &nameLength, nullptr, &type,
                                          reinterpret_cast<LPBYTE>(data), &dataBytes);
        if (result == ERROR_NO_MORE_ITEMS) break;
        if (result != ERROR_SUCCESS || type != REG_SZ) continue;
        const size_t chars = std::min<size_t>(dataBytes / sizeof(wchar_t), 63);
        std::wstring port(data, chars);
        while (!port.empty() && port.back() == L'\0') port.pop_back();
        if (!port.empty()) ports.push_back(UltraCanvas::PathToUtf8(std::filesystem::path(port)));   // path-string-ok: wide
    }
    RegCloseKey(key);
    std::sort(ports.begin(), ports.end());
    return ports;
}

#else  // POSIX

bool SerialPort::Open(const std::string& path, int baudRate, std::string& error) {
    Close();
    const int handle = ::open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (handle < 0) {
        error = "cannot open " + path + ": " + std::strerror(errno);
        return false;
    }
    // Two locks, because a USB serial port is shared ground: the Zigbee
    // backend looks at the same ttyUSB/ttyACM devices. flock is the
    // cooperative one other drivers and tools honour; TIOCEXCL makes the
    // kernel refuse every later open() of this tty until it is closed. The
    // Zigbee transport sets TIOCEXCL as well, so whichever backend holds a
    // stick, the other one cannot talk over it.
    if (flock(handle, LOCK_EX | LOCK_NB) != 0) {
        error = path + " is in use by another program";
        ::close(handle);
        return false;
    }
#ifdef TIOCEXCL
    ioctl(handle, TIOCEXCL);
#endif
    termios tty{};
    if (tcgetattr(handle, &tty) != 0) {
        error = "cannot read the settings of " + path + ": " + std::strerror(errno);
        ::close(handle);
        return false;
    }
    speed_t speed = B115200;
    switch (baudRate) {
        case 9600: speed = B9600; break;
        case 19200: speed = B19200; break;
        case 38400: speed = B38400; break;
        case 57600: speed = B57600; break;
        default: speed = B115200; break;
    }
    cfsetispeed(&tty, speed);
    cfsetospeed(&tty, speed);
    // 8N1, receiver on, no modem control, no flow control, raw both ways: the
    // Serial API carries 0x11 and 0x13, which XON/XOFF would swallow.
    tty.c_cflag &= ~static_cast<tcflag_t>(PARENB | CSTOPB | CSIZE | CRTSCTS);
    tty.c_cflag |= CS8 | CREAD | CLOCAL;
    tty.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO | ECHOE | ECHONL | ISIG | IEXTEN);
    tty.c_iflag &= ~static_cast<tcflag_t>(IXON | IXOFF | IXANY | INLCR | ICRNL | IGNCR | IGNBRK | BRKINT |
                                          PARMRK | ISTRIP | INPCK);
    tty.c_oflag &= ~static_cast<tcflag_t>(OPOST | ONLCR);
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    if (tcsetattr(handle, TCSANOW, &tty) != 0) {
        error = "cannot set 115200 8N1 on " + path + ": " + std::strerror(errno);
        ::close(handle);
        return false;
    }
    tcflush(handle, TCIOFLUSH);
    fd = handle;
    return true;
}

void SerialPort::Close() {
    if (fd >= 0) {
#ifdef TIOCNXCL
        ioctl(fd, TIOCNXCL);
#endif
        ::close(fd);
        fd = -1;
    }
}

bool SerialPort::IsOpen() const { return fd >= 0; }

bool SerialPort::Write(const uint8_t* bytes, size_t count) {
    if (fd < 0) return false;
    size_t written = 0;
    while (written < count) {
        const auto n = ::write(fd, bytes + written, count - written);
        if (n > 0) { written += static_cast<size_t>(n); continue; }
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            fd_set writable;
            FD_ZERO(&writable);
            FD_SET(fd, &writable);
            timeval wait{0, 20 * 1000};
            ::select(fd + 1, nullptr, &writable, nullptr, &wait);
            continue;
        }
        return false;
    }
    return true;
}

int SerialPort::Read(uint8_t* buffer, size_t capacity, int timeoutMs) {
    if (fd < 0) return -1;
    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(fd, &readable);
    timeval wait{timeoutMs / 1000, (timeoutMs % 1000) * 1000};
    const int ready = ::select(fd + 1, &readable, nullptr, nullptr, &wait);
    if (ready < 0) return errno == EINTR ? 0 : -1;
    if (ready == 0) return 0;
    const auto n = ::read(fd, buffer, capacity);
    if (n > 0) return static_cast<int>(n);
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    // Readable with nothing to read is end of file: the device went away.
    return -1;
}

void SerialPort::Flush() {
    if (fd >= 0) tcflush(fd, TCIFLUSH);
}

std::vector<std::string> SerialPort::ListCandidates() {
    std::vector<std::string> ports;
    std::set<std::string> seen;   // canonical device paths already listed
    auto add = [&](const std::filesystem::path& p) {
        std::error_code ec;
        const auto canonical = std::filesystem::canonical(p, ec);
        const std::string key = UltraCanvas::PathToUtf8(ec ? p : canonical);
        if (!seen.insert(key).second) return;
        ports.push_back(UltraCanvas::PathToUtf8(p));
    };
    std::error_code ec;
#ifdef __APPLE__
    // The call-out devices: cu.*, which do not wait for carrier detect.
    std::vector<std::filesystem::path> found;
    for (const auto& entry : std::filesystem::directory_iterator("/dev", ec)) {
        const std::string name = UltraCanvas::PathToUtf8(entry.path().filename());
        if (name.rfind("cu.usbmodem", 0) == 0 || name.rfind("cu.usbserial", 0) == 0 ||
            name.rfind("cu.SLAB_USBtoUART", 0) == 0 || name.rfind("cu.wchusbserial", 0) == 0) {
            found.push_back(entry.path());
        }
    }
    std::sort(found.begin(), found.end());
    for (const auto& p : found) add(p);
#else
    // by-id first: the name stays put when the stick moves to another USB
    // port, and it says what the device is.
    std::vector<std::filesystem::path> byId, plain;
    if (std::filesystem::is_directory("/dev/serial/by-id", ec)) {
        for (const auto& entry : std::filesystem::directory_iterator("/dev/serial/by-id", ec)) {
            byId.push_back(entry.path());
        }
    }
    for (const auto& entry : std::filesystem::directory_iterator("/dev", ec)) {
        const std::string name = UltraCanvas::PathToUtf8(entry.path().filename());
        if (name.rfind("ttyACM", 0) == 0 || name.rfind("ttyUSB", 0) == 0) plain.push_back(entry.path());
    }
    std::sort(byId.begin(), byId.end());
    std::sort(plain.begin(), plain.end());
    for (const auto& p : byId) add(p);
    for (const auto& p : plain) add(p);
#endif
    return ports;
}

#endif

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
