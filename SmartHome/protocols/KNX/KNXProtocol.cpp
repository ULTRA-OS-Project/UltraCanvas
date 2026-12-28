// KNXProtocol.cpp
// KNX Protocol Implementation for UltraCanvas SmartHome
// Version: 1.2.0 - devices made of group addresses, imported from any ETS export and kept; the tunnel
//                  opened at start, watched with heartbeats and opened again; one-bit values in the APCI
//                  (a switch telegram was malformed); routing sends L_Data.ind and reads its own frames;
//                  received data no longer cut short; a telegram waits for its own acknowledgement;
//                  callbacks off the receive thread; commands parse their numbers without throwing
// Version: 1.1.0 - IsHardwareAvailable searches for a gateway (once, up to 800 ms) instead of
//                  answering yes; recvfrom / sendto results are auto (MSVC has no POSIX size type);
//                  its progress lines go to stderr, not into an application's output
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "KNXProtocol.h"
#include "KNXDevices.h"
#include "KNXImport.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat / FormatFloatClassic - dot-decimal, non-throwing
#include "DataFormats/UltraCanvasJSON.h"
#include "../../../UltraCanvas/include/UltraCanvasPathUtf8.h"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <system_error>

// Platform-specific socket includes
#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <sys/types.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <poll.h>
    #include <sys/select.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

namespace UltraCanvas {
namespace SmartHome {

namespace {

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Digits only, and few enough to be a number here: std::stoi would throw on
// "x" and on 12 digits.
bool SmallNumber(const std::string& text, size_t maxDigits, int& value) {
    if (text.empty() || text.size() > maxDigits) return false;
    value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
    }
    return true;
}

std::vector<std::string> SplitSlash(const std::string& text) {
    std::vector<std::string> parts;
    std::string part;
    for (char c : text) {
        if (c == '/') {
            parts.push_back(part);
            part.clear();
        } else {
            part += c;
        }
    }
    parts.push_back(part);
    return parts;
}

// A whole number in [low, high], or false - never an exception.
bool IntParam(const std::map<std::string, std::string>& params, const char* key, long low, long high, long& out) {
    auto it = params.find(key);
    if (it == params.end()) return false;
    const std::string& text = it->second;
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str() || *end != '\0' || value < low || value > high) return false;
    out = value;
    return true;
}

bool FloatParam(const std::map<std::string, std::string>& params, const char* key, float& out) {
    auto it = params.find(key);
    return it != params.end() && UltraCanvas::TryParseFloat(it->second, out) && std::isfinite(out);
}

}  // namespace

// ============================================================================
// KNX ADDRESS PARSING
// ============================================================================

KNXIndividualAddress KNXIndividualAddress::FromString(const std::string& str) {
    KNXIndividualAddress addr;
    std::vector<std::string> parts;
    std::string part;
    for (char c : str) {
        if (c == '.') {
            parts.push_back(part);
            part.clear();
        } else {
            part += c;
        }
    }
    parts.push_back(part);
    int area = 0, line = 0, device = 0;
    if (parts.size() == 3 && SmallNumber(parts[0], 2, area) && SmallNumber(parts[1], 2, line) &&
        SmallNumber(parts[2], 3, device) && area <= 15 && line <= 15 && device <= 255) {
        addr.Area = static_cast<uint8_t>(area);
        addr.Line = static_cast<uint8_t>(line);
        addr.Device = static_cast<uint8_t>(device);
    }
    return addr;
}

KNXGroupAddress KNXGroupAddress::FromString(const std::string& str) {
    // main/middle/sub, main/sub, or the raw number; anything else is 0/0/0,
    // which no telegram may be sent to.
    const std::vector<std::string> parts = SplitSlash(str);
    int a = 0, b = 0, c = 0;
    if (parts.size() == 3 && SmallNumber(parts[0], 2, a) && SmallNumber(parts[1], 1, b) &&
        SmallNumber(parts[2], 3, c) && a <= 31 && b <= 7 && c <= 255) {
        return KNXGroupAddress(static_cast<uint8_t>(a), static_cast<uint8_t>(b), static_cast<uint8_t>(c));
    }
    if (parts.size() == 2 && SmallNumber(parts[0], 2, a) && SmallNumber(parts[1], 4, b) && a <= 31 && b <= 2047) {
        return KNXGroupAddress(static_cast<uint16_t>((a << 11) | b));
    }
    if (parts.size() == 1 && SmallNumber(parts[0], 5, a) && a <= 0xFFFF) {
        return KNXGroupAddress(static_cast<uint16_t>(a));
    }
    return KNXGroupAddress();
}

// ============================================================================
// DATAPOINT TYPE HELPERS
// ============================================================================

int GetDPTSize(KNXDatapointType dpt) {
    uint16_t major = static_cast<uint16_t>(dpt) >> 8;
    
    switch (major) {
        case 0x01: return 0;  // 1 bit (in APCI)
        case 0x02: return 0;  // 1 bit controlled
        case 0x03: return 0;  // 3 bit controlled
        case 0x04: return 1;  // Character
        case 0x05: return 1;  // 8-bit unsigned
        case 0x06: return 1;  // 8-bit signed
        case 0x07: return 2;  // 2-byte unsigned
        case 0x08: return 2;  // 2-byte signed
        case 0x09: return 2;  // 2-byte float
        case 0x0A: return 3;  // Time
        case 0x0B: return 3;  // Date
        case 0x0C: return 4;  // 4-byte unsigned
        case 0x0D: return 4;  // 4-byte signed
        case 0x0E: return 4;  // 4-byte float
        case 0x0F: return 4;  // Access data
        case 0x10: return 14; // String
        case 0x11: return 1;  // Scene number
        case 0x12: return 1;  // Scene control
        case 0x13: return 8;  // Date/Time
        case 0x14: return 1;  // 1-byte enum
        case 0xE8: return 3;  // RGB color
        default: return 0;
    }
}

std::string GetDPTName(KNXDatapointType dpt) {
    switch (dpt) {
        case KNXDatapointType::DPT_Switch: return "Switch";
        case KNXDatapointType::DPT_Bool: return "Boolean";
        case KNXDatapointType::DPT_UpDown: return "Up/Down";
        case KNXDatapointType::DPT_OpenClose: return "Open/Close";
        case KNXDatapointType::DPT_Scaling: return "Scaling %";
        case KNXDatapointType::DPT_Angle: return "Angle";
        case KNXDatapointType::DPT_Control_Dimming: return "Dimming Control";
        case KNXDatapointType::DPT_Control_Blinds: return "Blinds Control";
        case KNXDatapointType::DPT_Value_Temp: return "Temperature";
        case KNXDatapointType::DPT_Value_Humidity: return "Humidity";
        case KNXDatapointType::DPT_Value_Lux: return "Illuminance";
        case KNXDatapointType::DPT_Value_Power: return "Power";
        case KNXDatapointType::DPT_SceneNumber: return "Scene Number";
        case KNXDatapointType::DPT_HVAC_Mode: return "HVAC Mode";
        case KNXDatapointType::DPT_Colour_RGB: return "RGB Color";
        case KNXDatapointType::DPT_String_ASCII: return "String ASCII";
        default: return "Unknown";
    }
}

// ============================================================================
// KNX TELEGRAM
// ============================================================================

// A TP1 standard frame: control, source, destination, address type / hop
// count / length, TPCI, APCI. The length counts the octets after the TPCI.
std::vector<uint8_t> KNXTelegram::Encode() const {
    std::vector<uint8_t> frame;
    uint8_t ctrl = 0x90 | (static_cast<uint8_t>(Priority) << 2);   // standard frame
    if (!Repeated) ctrl |= 0x20;                                   // the "not repeated" bit
    frame.push_back(ctrl);
    const uint16_t srcRaw = Source.ToRaw();
    frame.push_back((srcRaw >> 8) & 0xFF);
    frame.push_back(srcRaw & 0xFF);
    frame.push_back((Destination.Raw >> 8) & 0xFF);
    frame.push_back(Destination.Raw & 0xFF);
    const bool inApci = Data.empty() || (ShortData && Data.size() == 1);
    const size_t length = inApci ? 1 : Data.size() + 1;
    frame.push_back(static_cast<uint8_t>((IsGroupAddress ? 0x80 : 0x00) | 0x60 | (length & 0x0F)));
    const auto apci = static_cast<uint8_t>(APCI);
    frame.push_back(static_cast<uint8_t>((apci >> 2) & 0x03));
    if (inApci) {
        frame.push_back(static_cast<uint8_t>(((apci & 0x03) << 6) | (Data.empty() ? 0 : (Data[0] & 0x3F))));
    } else {
        frame.push_back(static_cast<uint8_t>((apci & 0x03) << 6));
        frame.insert(frame.end(), Data.begin(), Data.end());
    }
    // Checksum: the odd parity of every octet before it, inverted.
    uint8_t check = 0xFF;
    for (uint8_t b : frame) check ^= b;
    frame.push_back(check);
    return frame;
}

KNXTelegram KNXTelegram::Decode(const std::vector<uint8_t>& raw) {
    KNXTelegram telegram;
    if (raw.size() < 8) return telegram;
    const uint8_t ctrl = raw[0];
    telegram.Priority = static_cast<KNXPriority>((ctrl >> 2) & 0x03);
    telegram.Repeated = !(ctrl & 0x20);
    telegram.Source = KNXIndividualAddress(static_cast<uint16_t>((raw[1] << 8) | raw[2]));
    telegram.Destination = KNXGroupAddress(static_cast<uint16_t>((raw[3] << 8) | raw[4]));
    telegram.IsGroupAddress = (raw[5] & 0x80) != 0;
    const size_t length = raw[5] & 0x0F;
    telegram.APCI = static_cast<KNXAPCI>(((raw[6] & 0x03) << 2) | (raw[7] >> 6));
    if (length <= 1) {
        // The value is in the APCI octet (none for a read).
        if (telegram.APCI != KNXAPCI::GroupValueRead) telegram.Data.push_back(raw[7] & 0x3F);
        telegram.ShortData = true;
    } else if (raw.size() >= 7 + length) {
        telegram.Data.assign(raw.begin() + 8, raw.begin() + 7 + static_cast<std::ptrdiff_t>(length));
    }
    return telegram;
}

bool KNXTelegram::GetBool() const {
    if (Data.empty()) return false;
    return (Data[0] & 0x01) != 0;
}

uint8_t KNXTelegram::GetUInt8() const {
    if (Data.empty()) return 0;
    return Data[0];
}

int8_t KNXTelegram::GetInt8() const {
    if (Data.empty()) return 0;
    return static_cast<int8_t>(Data[0]);
}

uint16_t KNXTelegram::GetUInt16() const {
    if (Data.size() < 2) return 0;
    return (Data[0] << 8) | Data[1];
}

int16_t KNXTelegram::GetInt16() const {
    if (Data.size() < 2) return 0;
    return static_cast<int16_t>((Data[0] << 8) | Data[1]);
}

uint32_t KNXTelegram::GetUInt32() const {
    if (Data.size() < 4) return 0;
    return (Data[0] << 24) | (Data[1] << 16) | (Data[2] << 8) | Data[3];
}

int32_t KNXTelegram::GetInt32() const {
    if (Data.size() < 4) return 0;
    return static_cast<int32_t>((Data[0] << 24) | (Data[1] << 16) | (Data[2] << 8) | Data[3]);
}

float KNXTelegram::GetFloat16() const {
    if (Data.size() < 2) return 0.0f;
    return KNXProtocol::DecodeFloat16(Data[0], Data[1]);
}

float KNXTelegram::GetFloat32() const {
    if (Data.size() < 4) return 0.0f;
    return KNXProtocol::DecodeFloat32(Data.data());
}

std::string KNXTelegram::GetString() const {
    std::string result;
    for (uint8_t b : Data) {
        if (b == 0) break;
        result += static_cast<char>(b);
    }
    return result;
}

void KNXTelegram::SetBool(bool value) {
    Data.clear();
    Data.push_back(value ? 0x01 : 0x00);
    ShortData = true;
}

void KNXTelegram::SetUInt8(uint8_t value) {
    Data.clear();
    Data.push_back(value);
}

void KNXTelegram::SetInt8(int8_t value) {
    Data.clear();
    Data.push_back(static_cast<uint8_t>(value));
}

void KNXTelegram::SetUInt16(uint16_t value) {
    Data.clear();
    Data.push_back((value >> 8) & 0xFF);
    Data.push_back(value & 0xFF);
}

void KNXTelegram::SetInt16(int16_t value) {
    SetUInt16(static_cast<uint16_t>(value));
}

void KNXTelegram::SetUInt32(uint32_t value) {
    Data.clear();
    Data.push_back((value >> 24) & 0xFF);
    Data.push_back((value >> 16) & 0xFF);
    Data.push_back((value >> 8) & 0xFF);
    Data.push_back(value & 0xFF);
}

void KNXTelegram::SetInt32(int32_t value) {
    SetUInt32(static_cast<uint32_t>(value));
}

void KNXTelegram::SetFloat16(float value) {
    Data.resize(2);
    KNXProtocol::EncodeFloat16(value, Data[0], Data[1]);
}

void KNXTelegram::SetFloat32(float value) {
    Data.resize(4);
    KNXProtocol::EncodeFloat32(value, Data.data());
}

void KNXTelegram::SetString(const std::string& value, size_t maxLen) {
    Data.clear();
    size_t len = std::min(value.length(), maxLen);
    for (size_t i = 0; i < len; i++) {
        Data.push_back(static_cast<uint8_t>(value[i]));
    }
    // Pad with zeros
    while (Data.size() < maxLen) {
        Data.push_back(0);
    }
}

void KNXTelegram::SetScaling(uint8_t percent) {
    Data.clear();
    // Scale 0-100 to 0-255
    uint8_t scaled = static_cast<uint8_t>((percent * 255) / 100);
    Data.push_back(scaled);
}

uint8_t KNXTelegram::GetScaling() const {
    if (Data.empty()) return 0;
    // Scale 0-255 to 0-100
    return static_cast<uint8_t>((Data[0] * 100) / 255);
}

// ============================================================================
// FLOAT CONVERSION (DPT 9.x and 14.x)
// ============================================================================

float KNXProtocol::DecodeFloat16(uint8_t high, uint8_t low) {
    // DPT 9.x: MEEEEMMM MMMMMMMM - 0.01 × M × 2^E, M a 12-bit two's
    // complement whose sign is the top bit.
    const int exp = (high >> 3) & 0x0F;
    int mant = ((high & 0x07) << 8) | low;
    if (high & 0x80) mant -= 2048;
    return static_cast<float>(0.01 * mant * std::pow(2.0, exp));
}

void KNXProtocol::EncodeFloat16(float value, uint8_t& high, uint8_t& low) {
    double m = static_cast<double>(value) * 100.0;
    int exp = 0;
    while ((m > 2047.0 || m < -2048.0) && exp < 15) {
        m /= 2.0;
        ++exp;
    }
    long mant = std::lround(m);
    if (mant > 2047 && exp < 15) {   // rounding up past the top
        mant = std::lround(m / 2.0);
        ++exp;
    }
    mant = std::max(-2048L, std::min(2047L, mant));
    const auto bits = static_cast<uint16_t>(mant & 0x0FFF);
    high = static_cast<uint8_t>(((bits >> 4) & 0x80) | (exp << 3) | ((bits >> 8) & 0x07));
    low = static_cast<uint8_t>(bits & 0xFF);
}

float KNXProtocol::DecodeFloat32(const uint8_t* data) {
    // DPT 14.x - IEEE 754 float (big endian)
    uint32_t raw = (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) |
                   (static_cast<uint32_t>(data[2]) << 8) | data[3];
    float result;
    std::memcpy(&result, &raw, sizeof(float));
    return result;
}

void KNXProtocol::EncodeFloat32(float value, uint8_t* data) {
    uint32_t raw;
    std::memcpy(&raw, &value, sizeof(float));
    data[0] = (raw >> 24) & 0xFF;
    data[1] = (raw >> 16) & 0xFF;
    data[2] = (raw >> 8) & 0xFF;
    data[3] = raw & 0xFF;
}

// ============================================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================================

KNXProtocol::KNXProtocol()
    : SmartHomeProtocolBase(SmartHomeProtocolType::KNX, "KNX") {
    protocolVersion = "1.2.0";
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

KNXProtocol::~KNXProtocol() {
    Shutdown();
#ifdef _WIN32
    WSACleanup();
#endif
}

// ============================================================================
// INITIALIZATION
// ============================================================================

bool KNXProtocol::Initialize() {
    if (initialized) return true;

    udpSocket = static_cast<int>(socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
    if (udpSocket == INVALID_SOCKET) {
        std::cerr << "[KNX] Failed to create socket" << std::endl;
        return false;
    }
    struct sockaddr_in localAddr;
    std::memset(&localAddr, 0, sizeof(localAddr));
    localAddr.sin_family = AF_INET;
    localAddr.sin_addr.s_addr = INADDR_ANY;
    localAddr.sin_port = htons(0);
    if (bind(udpSocket, reinterpret_cast<struct sockaddr*>(&localAddr), sizeof(localAddr)) < 0) {
        std::cerr << "[KNX] Failed to bind socket" << std::endl;
        closesocket(udpSocket);
        udpSocket = -1;
        return false;
    }

    // What was imported before, as devices the home adopts when it lists
    // them (nothing is announced: the home is not listening yet).
    LoadGroups();
    RebuildDevices(false);

    stopThreads = false;
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        notifyStop = false;
    }
    notifyThread = std::thread(&KNXProtocol::NotifyLoop, this);
    receiveThread = std::thread(&KNXProtocol::ReceiveLoop, this);
    linkThread = std::thread(&KNXProtocol::LinkLoop, this);
    initialized = true;
    SetState(ProtocolState::Ready);
    {
        // The link opens the tunnel at once when a gateway is known.
        std::lock_guard<std::mutex> lock(linkMutex);
        connectNow = true;
    }
    linkCondition.notify_all();
    std::cerr << "[KNX] Initialized" << std::endl;
    return true;
}

void KNXProtocol::Shutdown() {
    if (!initialized) return;
    Disconnect();
    EnableRouting(false);
    stopThreads = true;
    linkCondition.notify_all();
    {
        std::lock_guard<std::mutex> lock(ackMutex);
        ackCondition.notify_all();
    }
    {
        std::lock_guard<std::mutex> lock(connectMutex);
        connectCondition.notify_all();
    }
    if (linkThread.joinable()) linkThread.join();
    if (receiveThread.joinable()) receiveThread.join();
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        notifyStop = true;
    }
    notifyCondition.notify_all();
    if (notifyThread.joinable()) notifyThread.join();
    if (udpSocket != INVALID_SOCKET) {
        closesocket(udpSocket);
        udpSocket = -1;
    }
    if (routingSocket != INVALID_SOCKET) {
        closesocket(routingSocket);
        routingSocket = -1;
    }
    initialized = false;
    SetState(ProtocolState::Uninitialized);
    std::cerr << "[KNX] Shutdown complete" << std::endl;
}

// ============================================================================
// CONNECTION
// ============================================================================

void KNXProtocol::SetGateway(const std::string& ip, uint16_t port) {
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        gatewayIP = ip;
        gatewayPort = port;
        gatewaySetByHand = true;
    }
    std::lock_guard<std::mutex> lock(linkMutex);
    connectNow = true;
}

std::string KNXProtocol::GetGateway() const {
    std::lock_guard<std::mutex> lock(gatewayMutex);
    return gatewayIP + ":" + std::to_string(gatewayPort);
}

bool KNXProtocol::GatewayKnown() const {
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        if (gatewaySetByHand) return true;
    }
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        if (!discoveredGateways.empty()) return true;
    }
    std::lock_guard<std::mutex> lock(gatewayProbeMutex);
    return gatewayProbe == 1;
}

std::vector<uint8_t> KNXProtocol::Frame(KNXnetIPServiceType service, const std::vector<uint8_t>& body) {
    const auto type = static_cast<uint16_t>(service);
    const auto total = static_cast<uint16_t>(6 + body.size());
    std::vector<uint8_t> frame = {0x06, 0x10, static_cast<uint8_t>(type >> 8), static_cast<uint8_t>(type & 0xFF),
                                  static_cast<uint8_t>(total >> 8), static_cast<uint8_t>(total & 0xFF)};
    frame.insert(frame.end(), body.begin(), body.end());
    return frame;
}

bool KNXProtocol::SendTo(int sock, const std::string& ip, uint16_t port, const std::vector<uint8_t>& frame) {
    if (sock == INVALID_SOCKET) return false;
    struct sockaddr_in to;
    std::memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &to.sin_addr) != 1) return false;
    const auto sent = sendto(sock, reinterpret_cast<const char*>(frame.data()), static_cast<int>(frame.size()), 0,
                             reinterpret_cast<struct sockaddr*>(&to), sizeof(to));
    return sent == static_cast<decltype(sent)>(frame.size());
}

std::vector<uint8_t> KNXProtocol::LocalHpai() const {
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = gatewayIP;
        port = gatewayPort;
    }
    uint32_t localIP = 0;
    // The address this computer reaches the gateway from: what the routing
    // table picks for a socket "connected" to it (nothing is sent).
    auto probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe != INVALID_SOCKET) {
        struct sockaddr_in to;
        std::memset(&to, 0, sizeof(to));
        to.sin_family = AF_INET;
        to.sin_port = htons(port);
        if (inet_pton(AF_INET, ip.c_str(), &to.sin_addr) == 1 &&
            connect(probe, reinterpret_cast<struct sockaddr*>(&to), sizeof(to)) == 0) {
            struct sockaddr_in local;
            socklen_t length = sizeof(local);
            if (getsockname(probe, reinterpret_cast<struct sockaddr*>(&local), &length) == 0)
                localIP = ntohl(local.sin_addr.s_addr);
        }
        closesocket(probe);
    }
    struct sockaddr_in bound;
    socklen_t length = sizeof(bound);
    uint16_t localPort = 0;
    if (getsockname(udpSocket, reinterpret_cast<struct sockaddr*>(&bound), &length) == 0)
        localPort = ntohs(bound.sin_port);
    if (localIP == 0 || localPort == 0) localIP = 0, localPort = 0;   // route back
    return {0x08, 0x01, static_cast<uint8_t>(localIP >> 24), static_cast<uint8_t>(localIP >> 16),
            static_cast<uint8_t>(localIP >> 8), static_cast<uint8_t>(localIP),
            static_cast<uint8_t>(localPort >> 8), static_cast<uint8_t>(localPort)};
}

bool KNXProtocol::Connect() {
    if (!initialized && !Initialize()) return false;
    autoConnect = true;
    if (connected) return true;
    return SendConnectRequest();
}

bool KNXProtocol::SendConnectRequest() {
    // One attempt at a time: two answered requests would hold two of the
    // gateway's few tunnels.
    std::lock_guard<std::mutex> attempt(attemptMutex);
    if (connected) return true;
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = gatewayIP;
        port = gatewayPort;
    }
    {
        std::lock_guard<std::mutex> lock(connectMutex);
        connectAnswered = false;
        connectPending = true;
        connectStatus = 0xFF;
    }
    std::vector<uint8_t> body = LocalHpai();                 // control endpoint
    const std::vector<uint8_t> data = LocalHpai();           // data endpoint
    body.insert(body.end(), data.begin(), data.end());
    body.insert(body.end(), {0x04, static_cast<uint8_t>(KNXnetIPConnectionType::Tunnel),
                             static_cast<uint8_t>(KNXnetIPTunnelLayer::LinkLayer), 0x00});
    std::unique_lock<std::mutex> lock(connectMutex, std::defer_lock);
    if (!SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::ConnectRequest, body))) {
        lock.lock();
        connectPending = false;
        return false;
    }
    lock.lock();
    connectCondition.wait_for(lock, std::chrono::seconds(5), [this] { return connectAnswered || stopThreads.load(); });
    // An answer after this is for nobody: it is not taken.
    connectPending = false;
    if (!connectAnswered) return false;
    if (connectStatus != 0) {
        std::cerr << "[KNX] The gateway refused the tunnel (status " << static_cast<int>(connectStatus) << ")"
                  << std::endl;
        return false;
    }
    lock.unlock();
    ConnectionUp();
    return true;
}

void KNXProtocol::ConnectionUp() {
    heartbeatAnsweredMs = NowMs();
    std::string where = GetGateway();
    std::cerr << "[KNX] Connected to " << where << " (channel " << static_cast<int>(channelId) << ")" << std::endl;
    SmartHomeNetworkInfo info;
    info.NetworkId = where;
    info.NetworkName = "KNX";
    info.Protocol = SmartHomeProtocolType::KNX;
    info.Active = true;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        info.DeviceCount = static_cast<int>(deviceModels.size());
    }
    Notify([this, info]() {
        SetNetworkInfo(info);
        if (onConnection) onConnection(true, "Connected");
    });
    // Every device is reachable again; read what they hold now.
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        for (const auto& [id, model] : deviceModels) ids.push_back(id);
    }
    for (const std::string& id : ids) ReportDeviceChanged(id);
    QueueAllReads();
}

void KNXProtocol::ConnectionLost(const std::string& why) {
    if (!connected.exchange(false)) return;
    std::cerr << "[KNX] " << why << std::endl;
    {
        std::lock_guard<std::mutex> lock(ackMutex);
        ackCondition.notify_all();
    }
    Notify([this, why]() {
        if (!routingEnabled) ClearNetwork();
        if (onConnection) onConnection(false, why);
    });
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        for (const auto& [id, model] : deviceModels) ids.push_back(id);
    }
    for (const std::string& id : ids) ReportDeviceChanged(id);
}

void KNXProtocol::Disconnect() {
    autoConnect = false;
    if (!connected) return;
    std::vector<uint8_t> body = {channelId, 0x00};
    const std::vector<uint8_t> hpai = LocalHpai();
    body.insert(body.end(), hpai.begin(), hpai.end());
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = gatewayIP;
        port = gatewayPort;
    }
    SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::DisconnectRequest, body));
    ConnectionLost("Disconnected");
}

void KNXProtocol::EnableRouting(bool enable) {
    if (!initialized) return;
    if (enable && !routingEnabled) {
        // Routing telegrams go to the KNX port; the socket that hears them is
        // bound to it, shared with any other KNX program on this computer.
        if (routingSocket == INVALID_SOCKET) {
            auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (s == INVALID_SOCKET) return;
            int reuse = 1;
            setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#ifdef SO_REUSEPORT
            setsockopt(s, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif
            struct sockaddr_in local;
            std::memset(&local, 0, sizeof(local));
            local.sin_family = AF_INET;
            local.sin_addr.s_addr = INADDR_ANY;
            local.sin_port = htons(KNX_PORT);
            if (bind(s, reinterpret_cast<struct sockaddr*>(&local), sizeof(local)) < 0) {
                closesocket(s);
                std::cerr << "[KNX] Routing needs UDP port 3671, which cannot be had" << std::endl;
                return;
            }
            routingSocket = static_cast<int>(s);
        }
        struct ip_mreq mreq;
        inet_pton(AF_INET, KNX_MULTICAST_ADDR, &mreq.imr_multiaddr);
        mreq.imr_interface.s_addr = INADDR_ANY;
        if (setsockopt(routingSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&mreq),
                       sizeof(mreq)) == 0) {
            routingEnabled = true;
            std::cerr << "[KNX] Routing enabled (multicast " << KNX_MULTICAST_ADDR << ")" << std::endl;
            SmartHomeNetworkInfo info;
            info.NetworkId = KNX_MULTICAST_ADDR;
            info.NetworkName = "KNX";
            info.Protocol = SmartHomeProtocolType::KNX;
            info.Active = true;
            Notify([this, info]() { SetNetworkInfo(info); });
            QueueAllReads();
        }
    } else if (!enable && routingEnabled) {
        // The socket stays open until Shutdown (the receive thread may be
        // waiting on it); it leaves the group and its frames are ignored.
        struct ip_mreq mreq;
        inet_pton(AF_INET, KNX_MULTICAST_ADDR, &mreq.imr_multiaddr);
        mreq.imr_interface.s_addr = INADDR_ANY;
        setsockopt(routingSocket, IPPROTO_IP, IP_DROP_MEMBERSHIP, reinterpret_cast<const char*>(&mreq),
                   sizeof(mreq));
        routingEnabled = false;
        if (!connected) Notify([this]() { ClearNetwork(); });
        std::cerr << "[KNX] Routing disabled" << std::endl;
    }
}

// ============================================================================
// GATEWAY SEARCH
// ============================================================================

std::vector<KNXnetIPDeviceInfo> KNXProtocol::Search(int timeoutMs, bool firstOnly) {
    std::vector<KNXnetIPDeviceInfo> found;
    // A socket of its own: the search needs nothing initialised and leaves
    // the protocol's socket to its receive thread.
    auto probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe == INVALID_SOCKET) return found;
    struct sockaddr_in localAddr;
    std::memset(&localAddr, 0, sizeof(localAddr));
    localAddr.sin_family = AF_INET;
    localAddr.sin_addr.s_addr = INADDR_ANY;
    localAddr.sin_port = htons(0);
    if (bind(probe, reinterpret_cast<struct sockaddr*>(&localAddr), sizeof(localAddr)) < 0) {
        closesocket(probe);
        return found;
    }
    int broadcast = 1;
    setsockopt(probe, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));

    // SEARCH_REQUEST whose discovery endpoint is 0.0.0.0:0: the gateway
    // answers to the address and port the request came from (KNXnet/IP's
    // "route back"), which also works behind NAT.
    const uint8_t request[14] = {0x06, 0x10, 0x02, 0x01, 0x00, 0x0E, 0x08, 0x01, 0, 0, 0, 0, 0, 0};
    struct sockaddr_in to;
    std::memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(KNX_PORT);
    inet_pton(AF_INET, KNX_MULTICAST_ADDR, &to.sin_addr);
    sendto(probe, reinterpret_cast<const char*>(request), sizeof(request), 0,
           reinterpret_cast<struct sockaddr*>(&to), sizeof(to));
    to.sin_addr.s_addr = INADDR_BROADCAST;
    sendto(probe, reinterpret_cast<const char*>(request), sizeof(request), 0,
           reinterpret_cast<struct sockaddr*>(&to), sizeof(to));

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (true) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) break;
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(probe, &readable);
        timeval wait{};
        wait.tv_sec = static_cast<long>(left / 1000);
        wait.tv_usec = static_cast<long>((left % 1000) * 1000);
        // The first argument is ignored on Windows.
        if (select(static_cast<int>(probe) + 1, &readable, nullptr, nullptr, &wait) <= 0) break;
        uint8_t r[512];
        struct sockaddr_in from;
        socklen_t fromLen = sizeof(from);
        const auto received = recvfrom(probe, reinterpret_cast<char*>(r), sizeof(r), 0,
                                       reinterpret_cast<struct sockaddr*>(&from), &fromLen);
        // A SEARCH_RESPONSE (service 0x0202): the control endpoint's HPAI,
        // then the device-information DIB.
        if (received < 14 || r[0] != 0x06 || r[2] != 0x02 || r[3] != 0x02) continue;
        KNXnetIPDeviceInfo info;
        char text[INET_ADDRSTRLEN] = {0};
        const uint32_t hpaiIp = (static_cast<uint32_t>(r[8]) << 24) | (static_cast<uint32_t>(r[9]) << 16) |
                                (static_cast<uint32_t>(r[10]) << 8) | r[11];
        if (hpaiIp != 0) {
            struct in_addr a;
            a.s_addr = htonl(hpaiIp);
            inet_ntop(AF_INET, &a, text, sizeof(text));
        } else {
            inet_ntop(AF_INET, &from.sin_addr, text, sizeof(text));
        }
        info.IPAddress = text;
        const uint16_t hpaiPort = static_cast<uint16_t>((r[12] << 8) | r[13]);
        info.Port = hpaiPort != 0 ? hpaiPort : ntohs(from.sin_port);
        // DIB: length, type 1, medium, status, individual address, project
        // id, serial (6), multicast (4), MAC (6), name (30).
        const size_t d = 14;
        if (received >= static_cast<decltype(received)>(d + 54) && r[d + 1] == 0x01) {
            info.IndividualAddress = KNXIndividualAddress(static_cast<uint16_t>((r[d + 4] << 8) | r[d + 5]));
            info.ProjectInstallationID = static_cast<uint16_t>((r[d + 6] << 8) | r[d + 7]);
            std::ostringstream serial, mac;
            for (int i = 0; i < 6; ++i)
                serial << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(r[d + 8 + i]);
            for (int i = 0; i < 6; ++i) {
                if (i) mac << ':';
                mac << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(r[d + 18 + i]);
            }
            info.SerialNumber = serial.str();
            info.MACAddress = mac.str();
            char name[31] = {0};
            std::memcpy(name, &r[d + 24], 30);
            info.Name = name;
            // The supported-services DIB after it: family 4 tunnelling, 5 routing.
            const size_t s = d + r[d];
            if (s + 2 <= static_cast<size_t>(received) && r[s + 1] == 0x02) {
                for (size_t k = s + 2; k + 1 < s + r[s] && k + 1 < static_cast<size_t>(received); k += 2) {
                    if (r[k] == 0x04) info.SupportsTunneling = true;
                    if (r[k] == 0x05) info.SupportsRouting = true;
                }
            }
        }
        info.LastSeen = std::chrono::system_clock::now();
        const bool known = std::any_of(found.begin(), found.end(), [&](const KNXnetIPDeviceInfo& f) {
            return f.IPAddress == info.IPAddress && f.Port == info.Port;
        });
        if (!known) found.push_back(info);
        if (firstOnly) break;
    }
    closesocket(probe);
    return found;
}

std::vector<KNXnetIPDeviceInfo> KNXProtocol::SearchDevices(int timeoutMs) {
    auto gateways = Search(timeoutMs, false);
    std::lock_guard<std::mutex> lock(discoveredMutex);
    discoveredGateways = gateways;
    return gateways;
}

// ============================================================================
// DISCOVERY (SmartHome Interface)
// ============================================================================

bool KNXProtocol::StartDiscovery(int timeoutSeconds) {
    if (!initialized) return false;
    // The search runs on the link thread; a caller is not held up for it.
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        discoveredDevicesList.clear();
    }
    ClearDiscoveredDevices();
    discoveryMs = std::clamp(timeoutSeconds, 1, 10) * 1000;
    discovering = true;
    linkCondition.notify_all();
    return true;
}

void KNXProtocol::StopDiscovery() {
    discovering = false;
}

std::vector<SmartHomeDeviceInfo> KNXProtocol::GetDiscoveredDevices() const {
    std::lock_guard<std::mutex> lock(discoveredMutex);
    return discoveredDevicesList;
}

// ============================================================================
// PAIRING
// ============================================================================

bool KNXProtocol::PairDevice(const std::string&, const std::map<std::string, std::string>& params) {
    // KNX devices are commissioned with ETS; "pairing" is reaching the
    // gateway, at the address given if one is.
    if (params.count("ip")) {
        long port = 3671;
        IntParam(params, "port", 1, 65535, port);
        SetGateway(params.at("ip"), static_cast<uint16_t>(port));
    }
    return Connect();
}

bool KNXProtocol::UnpairDevice(const std::string& deviceId) {
    // A device's group addresses leave the table (until imported again).
    std::vector<uint16_t> addresses;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        auto it = deviceModels.find(deviceId);
        if (it != deviceModels.end()) {
            for (const auto& [role, address] : it->second.Roles) addresses.push_back(address.Raw);
        }
    }
    if (addresses.empty()) {
        const KNXGroupAddress address = ParseDeviceId(deviceId);
        if (address.Raw == 0) return false;
        addresses.push_back(address.Raw);
    }
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        for (uint16_t raw : addresses) groupObjects.erase(raw);
    }
    SaveGroups();
    RebuildDevices(true);
    return true;
}

// ============================================================================
// COMMANDS
// ============================================================================

bool KNXProtocol::SendCommand(const std::string& deviceId, const std::string& command,
                              const std::map<std::string, std::string>& params) {
    if (!connected && !routingEnabled) return false;

    {
        KNXDeviceModel model;
        bool found = false;
        {
            std::lock_guard<std::mutex> lock(modelMutex);
            auto it = deviceModels.find(deviceId);
            if (it != deviceModels.end()) {
                model = it->second;
                found = true;
            }
        }
        if (found) return DeviceCommand(model, command, params);
    }

    // A group address of its own ("knx-1/2/3" or the address parameter),
    // written as the command says, whatever device it is part of.
    KNXGroupAddress address = ParseDeviceId(deviceId);
    if (address.Raw == 0) {
        auto it = params.find("address");
        if (it == params.end()) return false;
        address = KNXGroupAddress::FromString(it->second);
        if (address.Raw == 0) return false;
    }
    long n = 0;
    if (command == "on" || command == "turnOn") return SwitchOn(address);
    if (command == "off" || command == "turnOff") return SwitchOff(address);
    if (command == "toggle") return SwitchToggle(address);
    if (command == "setLevel" || command == "setBrightness") {
        // A percentage here: the address is written as DPT 5.001.
        long level = 100;
        if (params.count("level") && !IntParam(params, "level", 0, 100, level)) return false;
        if (!params.count("level") && params.count("brightness") && !IntParam(params, "brightness", 0, 100, level))
            return false;
        return SetDimLevel(address, static_cast<uint8_t>(level));
    }
    if (command == "setColor" || command == "setColour") {
        long r = 255, g = 255, b = 255;
        if ((params.count("red") && !IntParam(params, "red", 0, 255, r)) ||
            (params.count("green") && !IntParam(params, "green", 0, 255, g)) ||
            (params.count("blue") && !IntParam(params, "blue", 0, 255, b)))
            return false;
        return GroupWriteRGB(address, static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    }
    if (command == "setPosition") {
        long position = 0;
        if (params.count("position") && !IntParam(params, "position", 0, 100, position)) return false;
        return SetBlindPosition(address, static_cast<uint8_t>(position));
    }
    if (command == "up") return MoveBlind(address, false);
    if (command == "down") return MoveBlind(address, true);
    if (command == "stop") return StopBlind(address);
    if (command == "setTemperature" || command == "setTargetTemp") {
        float temperature = 21.0f;
        if (params.count("temperature") && !FloatParam(params, "temperature", temperature)) return false;
        return SetTemperature(address, temperature);
    }
    if (command == "setHVACMode") {
        if (!IntParam(params, "mode", 0, 255, n)) return false;
        return SetHVACMode(address, static_cast<uint8_t>(n));
    }
    if (command == "activateScene" || command == "storeScene") {
        if (!IntParam(params, "scene", 0, 63, n)) return false;
        return ActivateScene(address, static_cast<uint8_t>(n), command == "storeScene");
    }
    if (command == "read") return GroupRead(address);
    return false;
}

bool KNXProtocol::GetDeviceState(const std::string& deviceId, std::map<std::string, std::string>& state) {
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        auto it = deviceModels.find(deviceId);
        if (it != deviceModels.end()) {
            state["online"] = (connected || routingEnabled) ? "true" : "false";
            for (const auto& [role, address] : it->second.Roles) {
                double value = 0;
                if (DecodeValue(address.Raw, value)) state[KNXRoleName(role)] = FormatFloatClassic(value, 2);
                state[std::string(KNXRoleName(role)) + "Address"] = address.ToString();
            }
            return true;
        }
    }

    KNXGroupAddress address = ParseDeviceId(deviceId);
    if (address.Raw == 0) return false;
    state["address"] = address.ToString();
    state["online"] = (connected || routingEnabled) ? "true" : "false";
    double value = 0;
    if (DecodeValue(address.Raw, value)) state["value"] = FormatFloatClassic(value, 2);
    const std::vector<uint8_t> bytes = GetGroupValue(address);
    if (!bytes.empty()) {
        std::ostringstream hex;
        for (uint8_t b : bytes) hex << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(b);
        state["rawValue"] = hex.str();
    }
    return true;
}

// ============================================================================
// GROUP COMMUNICATION
// ============================================================================

bool KNXProtocol::GroupWrite(const KNXGroupAddress& address, const std::vector<uint8_t>& value) {
    KNXTelegram telegram;
    telegram.Destination = address;
    telegram.APCI = KNXAPCI::GroupValueWrite;
    telegram.Data = value;
    // A one-byte value for a one-, two- or four-bit datapoint goes in the
    // APCI; every other value after it.
    if (value.size() == 1) {
        KNXGroupObject object;
        if (GetGroupObject(address, object) && object.DptMain >= 1 && object.DptMain <= 3)
            telegram.ShortData = true;
    }
    return SendTelegram(telegram);
}

bool KNXProtocol::GroupWriteBool(const KNXGroupAddress& address, bool value) {
    KNXTelegram telegram;
    telegram.Destination = address;
    telegram.APCI = KNXAPCI::GroupValueWrite;
    telegram.Data = {static_cast<uint8_t>(value ? 0x01 : 0x00)};
    telegram.ShortData = true;
    return SendTelegram(telegram);
}

bool KNXProtocol::GroupWriteScaling(const KNXGroupAddress& address, uint8_t percent) {
    const auto scaled = static_cast<uint8_t>(std::lround(std::min<int>(percent, 100) * 255.0 / 100.0));
    return GroupWrite(address, {scaled});
}

bool KNXProtocol::GroupWriteFloat16(const KNXGroupAddress& address, float value) {
    uint8_t high, low;
    EncodeFloat16(value, high, low);
    return GroupWrite(address, {high, low});
}

bool KNXProtocol::GroupWriteFloat32(const KNXGroupAddress& address, float value) {
    std::vector<uint8_t> data(4);
    EncodeFloat32(value, data.data());
    return GroupWrite(address, data);
}

bool KNXProtocol::GroupWriteUInt8(const KNXGroupAddress& address, uint8_t value) {
    return GroupWrite(address, {value});
}

bool KNXProtocol::GroupWriteUInt16(const KNXGroupAddress& address, uint16_t value) {
    return GroupWrite(address, {static_cast<uint8_t>((value >> 8) & 0xFF), static_cast<uint8_t>(value & 0xFF)});
}

bool KNXProtocol::GroupWriteUInt32(const KNXGroupAddress& address, uint32_t value) {
    return GroupWrite(address, {static_cast<uint8_t>((value >> 24) & 0xFF), static_cast<uint8_t>((value >> 16) & 0xFF),
                                static_cast<uint8_t>((value >> 8) & 0xFF), static_cast<uint8_t>(value & 0xFF)});
}

bool KNXProtocol::GroupWriteRGB(const KNXGroupAddress& address, uint8_t r, uint8_t g, uint8_t b) {
    return GroupWrite(address, {r, g, b});
}

bool KNXProtocol::GroupWriteScene(const KNXGroupAddress& address, uint8_t scene) {
    return GroupWrite(address, {static_cast<uint8_t>(scene & 0x3F)});
}

bool KNXProtocol::GroupWriteString(const KNXGroupAddress& address, const std::string& text) {
    std::vector<uint8_t> data(14, 0);
    const size_t len = std::min(text.length(), size_t(14));
    for (size_t i = 0; i < len; i++) data[i] = static_cast<uint8_t>(text[i]);
    return GroupWrite(address, data);
}

bool KNXProtocol::GroupRead(const KNXGroupAddress& address) {
    KNXTelegram telegram;
    telegram.Destination = address;
    telegram.APCI = KNXAPCI::GroupValueRead;
    return SendTelegram(telegram);
}

std::vector<uint8_t> KNXProtocol::GetGroupValue(const KNXGroupAddress& address) const {
    std::lock_guard<std::mutex> lock(valueCacheMutex);
    auto it = valueCache.find(address.Raw);
    if (it != valueCache.end()) return it->second;
    return {};
}

// ============================================================================
// DEVICE COMMANDS
// ============================================================================

bool KNXProtocol::SwitchOn(const KNXGroupAddress& address) { return GroupWriteBool(address, true); }
bool KNXProtocol::SwitchOff(const KNXGroupAddress& address) { return GroupWriteBool(address, false); }

bool KNXProtocol::SwitchToggle(const KNXGroupAddress& address) {
    auto value = GetGroupValue(address);
    const bool currentState = !value.empty() && (value[0] & 0x01);
    return GroupWriteBool(address, !currentState);
}

bool KNXProtocol::SetDimLevel(const KNXGroupAddress& address, uint8_t percent) {
    return GroupWriteScaling(address, percent);
}

bool KNXProtocol::StartDimming(const KNXGroupAddress& address, bool up, uint8_t steps) {
    // DPT 3.007: 0000CSSS - C the direction (1 brighter), SSS the step
    // (0 stops). Four bits: in the APCI.
    KNXTelegram telegram;
    telegram.Destination = address;
    telegram.APCI = KNXAPCI::GroupValueWrite;
    telegram.Data = {static_cast<uint8_t>((up ? 0x08 : 0x00) | (steps & 0x07))};
    telegram.ShortData = true;
    return SendTelegram(telegram);
}

bool KNXProtocol::StopDimming(const KNXGroupAddress& address) {
    return StartDimming(address, false, 0);
}

bool KNXProtocol::SetBlindPosition(const KNXGroupAddress& address, uint8_t percent) {
    return GroupWriteScaling(address, percent);
}

bool KNXProtocol::SetBlindSlat(const KNXGroupAddress& address, uint8_t percent) {
    return GroupWriteScaling(address, percent);
}

bool KNXProtocol::MoveBlind(const KNXGroupAddress& address, bool down) {
    return GroupWriteBool(address, down);   // DPT 1.008: 0 up, 1 down
}

bool KNXProtocol::StopBlind(const KNXGroupAddress& address) {
    return GroupWriteBool(address, true);   // DPT 1.007 / 1.010: any value stops a moving blind
}

bool KNXProtocol::SetHVACMode(const KNXGroupAddress& address, uint8_t mode) {
    return GroupWriteUInt8(address, mode);
}

bool KNXProtocol::SetTemperature(const KNXGroupAddress& address, float celsius) {
    return GroupWriteFloat16(address, celsius);
}

bool KNXProtocol::ActivateScene(const KNXGroupAddress& address, uint8_t scene, bool store) {
    // DPT 18.001: C0SSSSSS - C store (1) or recall (0), S the scene (0-63).
    const auto value = static_cast<uint8_t>((store ? 0x80 : 0x00) | (scene & 0x3F));
    return GroupWrite(address, {value});
}

// ============================================================================
// GROUP OBJECT MANAGEMENT
// ============================================================================

void KNXProtocol::RegisterGroupObject(const KNXGroupObject& obj) {
    if (obj.Address.Raw == 0) return;
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        KNXGroupObject copy = obj;
        if (copy.DptMain == 0 && copy.DPT != KNXDatapointType::DPT_Unknown) {
            const auto value = static_cast<uint16_t>(copy.DPT);
            copy.DptMain = value >> 8;
            copy.DptSub = (copy.DPT == KNXDatapointType::DPT_Colour_RGB) ? 600 : (value & 0xFF);
        }
        groupObjects[obj.Address.Raw] = copy;
    }
    SaveGroups();
    RebuildDevices(true);
}

void KNXProtocol::UnregisterGroupObject(const KNXGroupAddress& address) {
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        if (!groupObjects.erase(address.Raw)) return;
    }
    SaveGroups();
    RebuildDevices(true);
}

bool KNXProtocol::GetGroupObject(const KNXGroupAddress& address, KNXGroupObject& out) const {
    std::lock_guard<std::mutex> lock(groupObjectsMutex);
    auto it = groupObjects.find(address.Raw);
    if (it == groupObjects.end()) return false;
    out = it->second;
    return true;
}

std::map<uint16_t, KNXGroupObject> KNXProtocol::GetGroupObjects() const {
    std::lock_guard<std::mutex> lock(groupObjectsMutex);
    return groupObjects;
}

// ============================================================================
// PROJECT IMPORT
// ============================================================================

bool KNXProtocol::ImportProject(const std::string& filePath) {
    return ImportGroupAddresses(filePath);
}

bool KNXProtocol::ImportGroupAddresses(const std::string& filePath) {
    KNXImportResult result = ImportKNXGroupAddresses(filePath);
    if (result.Addresses.empty()) {
        {
            std::lock_guard<std::mutex> lock(modelMutex);
            lastImportError = result.Error.empty() ? "No group addresses in this file." : result.Error;
        }
        std::cerr << "[KNX] Import failed: " << result.Error << std::endl;
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        groupObjects.clear();
        for (KNXGroupObject& object : result.Addresses) {
            const uint16_t raw = object.Address.Raw;
            groupObjects[raw] = std::move(object);
        }
    }
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        lastImportError.clear();
        importFormat = result.Format;
    }
    RebuildDevices(true);
    SaveGroups();
    QueueAllReads();
    std::cerr << "[KNX] Imported " << result.Addresses.size() << " group addresses (" << result.Format << ")"
              << std::endl;
    return true;
}

std::string KNXProtocol::GetLastImportError() const {
    std::lock_guard<std::mutex> lock(modelMutex);
    return lastImportError;
}

void KNXProtocol::ClearProject() {
    project = KNXProject();
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        groupObjects.clear();
    }
    SaveGroups();
    RebuildDevices(true);
}

// ============================================================================
// TELEGRAM SEND/RECEIVE
// ============================================================================

std::vector<uint8_t> KNXProtocol::BuildCemi(const KNXTelegram& telegram, uint8_t messageCode) {
    std::vector<uint8_t> cemi;
    cemi.push_back(messageCode);
    cemi.push_back(0x00);   // no additional information
    // Control 1: standard frame, not repeated, broadcast, the priority.
    cemi.push_back(static_cast<uint8_t>(0xB0 | ((static_cast<uint8_t>(telegram.Priority) & 0x03) << 2)));
    // Control 2: the destination's kind, hop count 6.
    cemi.push_back(telegram.IsGroupAddress ? 0xE0 : 0x60);
    // Source 0.0.0: the gateway puts its own (the tunnel's) address there.
    const uint16_t source = telegram.Source.ToRaw();
    cemi.push_back(static_cast<uint8_t>(source >> 8));
    cemi.push_back(static_cast<uint8_t>(source & 0xFF));
    cemi.push_back(static_cast<uint8_t>(telegram.Destination.Raw >> 8));
    cemi.push_back(static_cast<uint8_t>(telegram.Destination.Raw & 0xFF));
    // The octets after the TPCI: the APCI, then the value when it is not in it.
    const bool inApci = telegram.Data.empty() || (telegram.ShortData && telegram.Data.size() == 1);
    cemi.push_back(static_cast<uint8_t>(inApci ? 1 : telegram.Data.size() + 1));
    const auto apci = static_cast<uint8_t>(telegram.APCI);
    cemi.push_back(static_cast<uint8_t>((apci >> 2) & 0x03));   // TPCI: data group, the APCI's top bits
    if (inApci) {
        const uint8_t value = telegram.Data.empty() ? 0 : (telegram.Data[0] & 0x3F);
        cemi.push_back(static_cast<uint8_t>(((apci & 0x03) << 6) | value));
    } else {
        cemi.push_back(static_cast<uint8_t>((apci & 0x03) << 6));
        cemi.insert(cemi.end(), telegram.Data.begin(), telegram.Data.end());
    }
    return cemi;
}

bool KNXProtocol::SendTelegram(const KNXTelegram& telegram) {
    if (!connected && !routingEnabled) return false;
    if (telegram.Destination.Raw == 0 && telegram.IsGroupAddress) return false;
    // The receive thread hears the acknowledgement; it cannot also wait for it.
    if (std::this_thread::get_id() == receiveThread.get_id()) return false;

    std::lock_guard<std::mutex> sending(sendMutex);
    bool sent = false;
    if (connected) {
        const std::vector<uint8_t> cemi = BuildCemi(telegram, 0x11);   // L_Data.req
        std::string ip;
        uint16_t port = 0;
        {
            std::lock_guard<std::mutex> lock(gatewayMutex);
            ip = dataIP.empty() ? gatewayIP : dataIP;
            port = dataPort ? dataPort : gatewayPort;
        }
        // Sent again once when the acknowledgement does not come in a second;
        // twice unanswered, the tunnel is broken (KNXnet/IP 03_08_04 2.6).
        for (int attempt = 0; attempt < 2 && connected && !sent; ++attempt) {
            const uint8_t sequence = sendSequence;
            std::vector<uint8_t> body = {0x04, channelId, sequence, 0x00};
            body.insert(body.end(), cemi.begin(), cemi.end());
            {
                std::lock_guard<std::mutex> lock(ackMutex);
                ackReceived = false;
            }
            if (!SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::TunnelingRequest, body))) return false;
            std::unique_lock<std::mutex> lock(ackMutex);
            const bool answered = ackCondition.wait_for(lock, std::chrono::seconds(1), [&] {
                return (ackReceived && ackSequence == sequence) || stopThreads.load() || !connected.load();
            });
            if (answered && ackReceived && ackSequence == sequence) {
                if (ackStatus != 0) return false;
                ++sendSequence;
                sent = true;
            }
        }
        if (!sent) {
            if (connected && !stopThreads) ConnectionLost("The gateway did not acknowledge a telegram");
            return false;
        }
    } else {
        const std::vector<uint8_t> cemi = BuildCemi(telegram, 0x29);   // L_Data.ind
        sent = SendTo(udpSocket, KNX_MULTICAST_ADDR, KNX_PORT, Frame(KNXnetIPServiceType::RoutingIndication, cemi));
        if (!sent) return false;
    }

    // What was written is the address's value now: the home sees it before
    // (or without) a status coming back.
    if (telegram.IsGroupAddress && telegram.APCI == KNXAPCI::GroupValueWrite) {
        std::vector<uint8_t> value = telegram.Data;
        if (telegram.ShortData && !value.empty()) value[0] &= 0x3F;
        {
            std::lock_guard<std::mutex> lock(valueCacheMutex);
            valueCache[telegram.Destination.Raw] = value;
            valueCacheTime[telegram.Destination.Raw] = std::chrono::system_clock::now();
        }
        NotifyGroupValue(telegram.Destination, value);
    }
    NotifyTelegram(telegram);
    return true;
}

void KNXProtocol::ReceiveLoop() {
    std::vector<uint8_t> buffer(1024);
    while (!stopThreads) {
        fd_set readable;
        FD_ZERO(&readable);
        int highest = udpSocket;
        FD_SET(udpSocket, &readable);
        const int routing = routingSocket;
        if (routing != INVALID_SOCKET) {
            FD_SET(routing, &readable);
            highest = std::max(highest, routing);
        }
        timeval wait{};
        wait.tv_sec = 0;
        wait.tv_usec = 200000;
        if (select(highest + 1, &readable, nullptr, nullptr, &wait) <= 0) continue;
        for (const int sock : {static_cast<int>(udpSocket), routing}) {
            if (sock == INVALID_SOCKET || !FD_ISSET(sock, &readable)) continue;
            struct sockaddr_in from;
            socklen_t fromLen = sizeof(from);
            const auto received = recvfrom(sock, reinterpret_cast<char*>(buffer.data()),
                                           static_cast<int>(buffer.size()), 0,
                                           reinterpret_cast<struct sockaddr*>(&from), &fromLen);
            if (received <= 0) continue;
            ProcessKNXnetIPFrame(std::vector<uint8_t>(buffer.begin(), buffer.begin() + received), sock == routing);
        }
    }
}

void KNXProtocol::LinkLoop() {
    int64_t nextAttemptMs = 0, backoffMs = 2000;
    int64_t heartbeatSentMs = 0, nextReadMs = 0;
    int missed = 0;
    bool wasConnected = false;
    while (!stopThreads) {
        bool now = false;
        {
            std::unique_lock<std::mutex> lock(linkMutex);
            const auto wait = readQueue.empty() ? std::chrono::milliseconds(250) : std::chrono::milliseconds(50);
            linkCondition.wait_for(lock, wait, [this] { return stopThreads || connectNow || discovering; });
            now = connectNow;
            connectNow = false;
        }
        if (stopThreads) break;
        const int64_t t = NowMs();

        // A search the home asked for.
        if (discovering) {
            const auto gateways = Search(discoveryMs, false);
            std::vector<SmartHomeDeviceInfo> infos;
            for (const auto& gw : gateways) {
                SmartHomeDeviceInfo info;
                info.DeviceId = "knx-gw-" + gw.IPAddress;
                info.Name = gw.Name.empty() ? "KNX Gateway" : gw.Name;
                info.Manufacturer = "KNX";
                info.Model = "KNXnet/IP Gateway";
                info.SerialNumber = gw.SerialNumber;
                info.Protocol = SmartHomeProtocolType::KNX;
                info.Category = SmartHomeDeviceCategory::Gateway;
                info.State = SmartHomeDeviceState::Online;
                info.Reachable = true;
                infos.push_back(info);
            }
            {
                std::lock_guard<std::mutex> lock(discoveredMutex);
                if (!gateways.empty()) discoveredGateways = gateways;
                discoveredDevicesList = infos;
            }
            discovering = false;
            Notify([this, gateways, infos]() {
                for (const auto& info : infos) AddDiscoveredDevice(info);
                if (onDeviceDiscovered)
                    for (const auto& gw : gateways) onDeviceDiscovered(gw);
            });
            if (!connected && !gateways.empty()) now = true;
        }

        // The tunnel: opened, watched, opened again.
        if (!connected && autoConnect && GatewayKnown() && (now || t >= nextAttemptMs)) {
            if (SendConnectRequest()) {
                backoffMs = 2000;
            } else {
                nextAttemptMs = NowMs() + backoffMs;
                backoffMs = std::min<int64_t>(backoffMs * 2, 60000);
            }
        }
        if (connected) {
            if (!wasConnected) {
                heartbeatSentMs = 0;
                missed = 0;
            }
            const int64_t answered = heartbeatAnsweredMs;
            if (heartbeatSentMs > answered && t - heartbeatSentMs > 10000) {
                // Unanswered for ten seconds: asked again, three times.
                if (++missed >= 3) {
                    ConnectionLost("The KNX gateway stopped answering");
                    nextAttemptMs = t + 2000;
                } else {
                    SendConnectionstateRequest();
                    heartbeatSentMs = t;
                }
            } else if (heartbeatSentMs <= answered && t - std::max(heartbeatSentMs, answered) >= 60000) {
                missed = 0;
                SendConnectionstateRequest();
                heartbeatSentMs = t;
            }
        } else if (wasConnected) {
            nextAttemptMs = std::max(nextAttemptMs, t + 2000);
        }
        wasConnected = connected;

        // Reads, paced so a large installation does not flood the line.
        if ((connected || routingEnabled) && t >= nextReadMs) {
            uint16_t raw = 0;
            {
                std::lock_guard<std::mutex> lock(linkMutex);
                if (!readQueue.empty()) {
                    raw = readQueue.front();
                    readQueue.erase(readQueue.begin());
                }
            }
            if (raw != 0) {
                GroupRead(KNXGroupAddress(raw));
                nextReadMs = NowMs() + 50;
            }
        }
    }
}

void KNXProtocol::QueueReads(const std::vector<uint16_t>& addresses) {
    {
        std::lock_guard<std::mutex> lock(linkMutex);
        for (uint16_t raw : addresses)
            if (raw != 0 && std::find(readQueue.begin(), readQueue.end(), raw) == readQueue.end())
                readQueue.push_back(raw);
    }
    linkCondition.notify_all();
}

void KNXProtocol::QueueAllReads() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        for (const auto& [id, model] : deviceModels) ids.push_back(id);
    }
    for (const std::string& id : ids) RefreshDevice(id);
}

void KNXProtocol::ProcessKNXnetIPFrame(const std::vector<uint8_t>& frame, bool routing) {
    if (frame.size() < 6 || frame[0] != 0x06 || frame[1] != 0x10) return;
    const size_t total = static_cast<size_t>((frame[4] << 8) | frame[5]);
    if (total < 6 || total > frame.size()) return;
    const std::vector<uint8_t> data(frame.begin(), frame.begin() + static_cast<std::ptrdiff_t>(total));
    const auto service = static_cast<KNXnetIPServiceType>((frame[2] << 8) | frame[3]);
    if (routing) {
        if (service == KNXnetIPServiceType::RoutingIndication && routingEnabled)
            HandleCemi(data.data() + 6, data.size() - 6);
        return;
    }
    switch (service) {
        case KNXnetIPServiceType::ConnectResponse: HandleConnectResponse(data); break;
        case KNXnetIPServiceType::ConnectionstateResponse: HandleConnectionstateResponse(data); break;
        case KNXnetIPServiceType::DisconnectRequest: HandleDisconnectRequest(data); break;
        case KNXnetIPServiceType::TunnelingRequest: HandleTunnelingRequest(data); break;
        case KNXnetIPServiceType::TunnelingAck: HandleTunnelingAck(data); break;
        case KNXnetIPServiceType::RoutingIndication:
            if (routingEnabled) HandleCemi(data.data() + 6, data.size() - 6);
            break;
        default: break;
    }
}

void KNXProtocol::HandleConnectResponse(const std::vector<uint8_t>& data) {
    if (data.size() < 8) return;
    std::lock_guard<std::mutex> lock(connectMutex);
    if (!connectPending || connectAnswered) return;
    connectStatus = data[7];
    if (connectStatus == 0x00) {
        channelId = data[6];
        sendSequence = 0;
        receiveSequence = 0;
        // The data endpoint the gateway wants tunnelling requests at.
        std::string ip;
        uint16_t port = 0;
        if (data.size() >= 16 && data[8] == 0x08) {
            const uint32_t a = (static_cast<uint32_t>(data[10]) << 24) | (static_cast<uint32_t>(data[11]) << 16) |
                               (static_cast<uint32_t>(data[12]) << 8) | data[13];
            port = static_cast<uint16_t>((data[14] << 8) | data[15]);
            if (a != 0 && port != 0) {
                char text[INET_ADDRSTRLEN] = {0};
                struct in_addr in;
                in.s_addr = htonl(a);
                inet_ntop(AF_INET, &in, text, sizeof(text));
                ip = text;
            } else {
                port = 0;
            }
        }
        {
            std::lock_guard<std::mutex> g(gatewayMutex);
            dataIP = ip;
            dataPort = port;
        }
        // The connection response data block: the tunnel's own address.
        if (data.size() >= 20 && data[16] == 0x04 && data[17] == 0x04)
            tunnelAddress = KNXIndividualAddress(static_cast<uint16_t>((data[18] << 8) | data[19]));
        connected = true;
    }
    connectAnswered = true;
    connectCondition.notify_all();
}

void KNXProtocol::HandleConnectionstateResponse(const std::vector<uint8_t>& data) {
    if (data.size() < 8 || data[6] != channelId) return;
    if (data[7] == 0x00) {
        heartbeatAnsweredMs = NowMs();
    } else {
        ConnectionLost("The KNX gateway closed the tunnel (status " + std::to_string(data[7]) + ")");
    }
}

void KNXProtocol::HandleDisconnectRequest(const std::vector<uint8_t>& data) {
    if (data.size() < 8 || data[6] != channelId) return;
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = gatewayIP;
        port = gatewayPort;
    }
    SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::DisconnectResponse, {data[6], 0x00}));
    ConnectionLost("The KNX gateway closed the tunnel");
}

void KNXProtocol::HandleTunnelingRequest(const std::vector<uint8_t>& data) {
    if (data.size() < 10 || data[6] != 0x04) return;
    const uint8_t rxChannel = data[7];
    const uint8_t rxSequence = data[8];
    if (rxChannel != channelId || !connected) return;
    if (rxSequence == receiveSequence) {
        SendTunnelingAck(rxChannel, rxSequence);
        ++receiveSequence;
        HandleCemi(data.data() + 10, data.size() - 10);
    } else if (static_cast<uint8_t>(rxSequence + 1) == receiveSequence) {
        // Sent again because our acknowledgement was lost: acknowledged,
        // not acted on twice.
        SendTunnelingAck(rxChannel, rxSequence);
    }
    // Anything else is out of order and dropped, as the protocol says.
}

void KNXProtocol::HandleTunnelingAck(const std::vector<uint8_t>& data) {
    if (data.size() < 10 || data[7] != channelId) return;
    std::lock_guard<std::mutex> lock(ackMutex);
    ackReceived = true;
    ackSequence = data[8];
    ackStatus = data[9];
    ackCondition.notify_all();
}

void KNXProtocol::HandleCemi(const uint8_t* cemi, size_t length) {
    if (length < 2) return;
    const uint8_t code = cemi[0];
    // L_Data.ind: a telegram on the bus. L_Data.con: the gateway saying one
    // of ours went out (or, with the error bit, did not).
    if (code != 0x29 && code != 0x2E) return;
    const size_t at = 2 + static_cast<size_t>(cemi[1]);
    if (length < at + 9) return;
    const uint8_t ctrl1 = cemi[at];
    const uint8_t ctrl2 = cemi[at + 1];
    if (code == 0x2E && (ctrl1 & 0x01)) return;
    const size_t npdu = cemi[at + 6];
    if (npdu < 1 || length < at + 8 + npdu) return;

    KNXTelegram telegram;
    telegram.Source = KNXIndividualAddress(static_cast<uint16_t>((cemi[at + 2] << 8) | cemi[at + 3]));
    telegram.Destination = KNXGroupAddress(static_cast<uint16_t>((cemi[at + 4] << 8) | cemi[at + 5]));
    telegram.IsGroupAddress = (ctrl2 & 0x80) != 0;
    telegram.Priority = static_cast<KNXPriority>((ctrl1 >> 2) & 0x03);
    telegram.Repeated = !(ctrl1 & 0x20);
    const uint8_t tpci = cemi[at + 7];
    const uint8_t apciByte = cemi[at + 8];
    // Group data only (a TPCI of 0000 00xx); connection-oriented frames are
    // not for us.
    if ((tpci & 0xFC) != 0) return;
    const int apci = ((tpci & 0x03) << 2) | (apciByte >> 6);
    if (apci > 2) return;
    telegram.APCI = static_cast<KNXAPCI>(apci);
    if (npdu == 1) {
        telegram.ShortData = true;
        if (telegram.APCI != KNXAPCI::GroupValueRead) telegram.Data.push_back(apciByte & 0x3F);
    } else {
        telegram.Data.assign(cemi + at + 9, cemi + at + 8 + npdu);
    }

    if (telegram.IsGroupAddress && telegram.Destination.Raw != 0 &&
        (telegram.APCI == KNXAPCI::GroupValueWrite || telegram.APCI == KNXAPCI::GroupValueResponse)) {
        {
            std::lock_guard<std::mutex> lock(valueCacheMutex);
            valueCache[telegram.Destination.Raw] = telegram.Data;
            valueCacheTime[telegram.Destination.Raw] = std::chrono::system_clock::now();
        }
        NotifyGroupValue(telegram.Destination, telegram.Data);
    }
    NotifyTelegram(telegram);
}

void KNXProtocol::SendTunnelingAck(uint8_t rxChannel, uint8_t rxSequence) {
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = dataIP.empty() ? gatewayIP : dataIP;
        port = dataPort ? dataPort : gatewayPort;
    }
    SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::TunnelingAck, {0x04, rxChannel, rxSequence, 0x00}));
}

void KNXProtocol::SendConnectionstateRequest() {
    std::vector<uint8_t> body = {channelId, 0x00};
    const std::vector<uint8_t> hpai = LocalHpai();
    body.insert(body.end(), hpai.begin(), hpai.end());
    std::string ip;
    uint16_t port = 0;
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        ip = gatewayIP;
        port = gatewayPort;
    }
    SendTo(udpSocket, ip, port, Frame(KNXnetIPServiceType::ConnectionstateRequest, body));
}

// ============================================================================
// HELPER METHODS
// ============================================================================

SmartHomeDeviceInfo KNXProtocol::ConvertToDeviceInfo(const KNXGroupObject& obj) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = MakeDeviceId(obj.Address);
    info.Name = obj.Name.empty() ? obj.Address.ToString() : obj.Name;
    info.Manufacturer = "KNX";
    info.Model = GetDPTName(obj.DPT);
    info.Protocol = SmartHomeProtocolType::KNX;
    info.Category = DetermineCategory(obj);
    info.State = (connected || routingEnabled) ? SmartHomeDeviceState::Online : SmartHomeDeviceState::Offline;
    return info;
}

SmartHomeDeviceCategory KNXProtocol::DetermineCategory(const KNXGroupObject& obj) const {
    switch (KNXRoleOf(obj)) {
        case KNXRole::Switch: case KNXRole::SwitchState: return SmartHomeDeviceCategory::Switch;
        case KNXRole::Brightness: case KNXRole::BrightnessState: case KNXRole::Dimming: case KNXRole::Colour:
        case KNXRole::ColourState: case KNXRole::ColourTemp: case KNXRole::ColourTempState:
            return SmartHomeDeviceCategory::Light;
        case KNXRole::UpDown: case KNXRole::StepStop: case KNXRole::Position: case KNXRole::PositionState:
        case KNXRole::Slat: case KNXRole::SlatState:
            return SmartHomeDeviceCategory::Blind;
        case KNXRole::Setpoint: case KNXRole::SetpointState: case KNXRole::HvacMode: case KNXRole::HvacModeState:
        case KNXRole::Heating:
            return SmartHomeDeviceCategory::Thermostat;
        case KNXRole::Scene: case KNXRole::Other: return SmartHomeDeviceCategory::Unknown;
        default: return SmartHomeDeviceCategory::Sensor;
    }
}

std::string KNXProtocol::MakeDeviceId(const KNXGroupAddress& address) const {
    return "knx-" + address.ToString();
}

KNXGroupAddress KNXProtocol::ParseDeviceId(const std::string& deviceId) const {
    if (deviceId.compare(0, 4, "knx-") == 0) return KNXGroupAddress::FromString(deviceId.substr(4));
    return KNXGroupAddress();
}

// ============================================================================
// NOTIFICATIONS
// ============================================================================

void KNXProtocol::Notify(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        // Before Initialize and after Shutdown nobody is told anything.
        if (notifyStop || !notifyThread.joinable()) return;
        notifyQueue.push_back(std::move(task));
    }
    notifyCondition.notify_one();
}

void KNXProtocol::ReportDeviceChanged(const std::string& deviceId) {
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        if (notifyStop || !notifyThread.joinable()) return;
        pendingChanges.insert(deviceId);
    }
    notifyCondition.notify_one();
}

void KNXProtocol::NotifyLoop() {
    while (true) {
        std::deque<std::function<void()>> tasks;
        std::set<std::string> changes;
        {
            std::unique_lock<std::mutex> lock(notifyMutex);
            notifyCondition.wait(lock, [this] { return notifyStop || !notifyQueue.empty() || !pendingChanges.empty(); });
            if (notifyStop && notifyQueue.empty() && pendingChanges.empty()) return;
            tasks.swap(notifyQueue);
            changes.swap(pendingChanges);
        }
        for (auto& task : tasks) task();
        // Several values of one device in a burst are one update.
        for (const std::string& id : changes) {
            SmartHomeDeviceInfo info = GetKNXDeviceInfo(id);
            if (!info.DeviceId.empty()) UpdatePairedDevice(info);
        }
    }
}

void KNXProtocol::NotifyTelegram(const KNXTelegram& telegram) {
    if (!onTelegram) return;
    Notify([this, telegram]() {
        if (onTelegram) onTelegram(telegram);
    });
}

void KNXProtocol::NotifyGroupValue(const KNXGroupAddress& address, const std::vector<uint8_t>& value) {
    if (onGroupValue) {
        Notify([this, address, value]() {
            if (onGroupValue) onGroupValue(address, value);
        });
    }
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        auto it = addressDevices.find(address.Raw);
        if (it != addressDevices.end()) ids = it->second;
    }
    for (const std::string& id : ids) ReportDeviceChanged(id);
}

// ============================================================================
// INTERFACE METHODS
// ============================================================================

std::vector<SmartHomeDeviceCategory> KNXProtocol::GetSupportedDeviceCategories() const {
    // What KNX installations actually carry: lighting, blinds, heating, the
    // sensors that drive them, and the gateway itself.
    return {
        SmartHomeDeviceCategory::Light, SmartHomeDeviceCategory::Switch,     SmartHomeDeviceCategory::Plug,
        SmartHomeDeviceCategory::Blind, SmartHomeDeviceCategory::Thermostat, SmartHomeDeviceCategory::Sensor,
        SmartHomeDeviceCategory::Fan,   SmartHomeDeviceCategory::Gateway,
    };
}

bool KNXProtocol::IsHardwareAvailable() const {
    // KNXnet/IP needs no local adapter, only a gateway on the network. A
    // socket can always be opened, so answering "always" made every start of
    // an application take KNX for a radio that was there: the home became an
    // empty KNX home wherever no gateway existed. The hardware is there when a
    // gateway was named, or answers a search - asked once and the answer kept
    // (a gateway plugged in later is found at the next start).
    {
        std::lock_guard<std::mutex> lock(gatewayMutex);
        if (gatewaySetByHand) return true;
    }
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        if (!discoveredGateways.empty()) return true;
    }
    {
        // An installation imported before (or a gateway named then, which
        // is kept with it): the home has KNX, found on the bus or not yet.
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        if (!groupObjects.empty()) return true;
    }
    if (!initialized) {
        std::error_code ec;
        const std::string table = GetGroupFilePath();
        if (!table.empty() && std::filesystem::exists(PathFromUtf8(table), ec)) return true;
    }
    std::lock_guard<std::mutex> lock(gatewayProbeMutex);
    if (gatewayProbe < 0) {
        uint16_t port = KNX_PORT;
        const std::string found = ProbeForGateway(800, &port);
        gatewayProbe = found.empty() ? 0 : 1;
        if (!found.empty()) {
            // The gateway to tunnel to is the one that answered.
            auto* self = const_cast<KNXProtocol*>(this);
            std::lock_guard<std::mutex> g(self->gatewayMutex);
            self->gatewayIP = found;
            self->gatewayPort = port;
        }
    }
    return gatewayProbe == 1;
}

std::string KNXProtocol::ProbeForGateway(int timeoutMs, uint16_t* port) {
    const auto found = Search(timeoutMs, true);
    if (found.empty()) return std::string();
    if (port) *port = found.front().Port;
    return found.front().IPAddress;
}

std::string KNXProtocol::GetHardwareInfo() const {
    const std::string where = GetGateway();
    if (connected) return "KNXnet/IP gateway " + where;
    if (routingEnabled) return "KNXnet/IP routing (" + std::string(KNX_MULTICAST_ADDR) + ")";
    return "KNXnet/IP (not connected; gateway " + where + ")";
}

std::vector<std::string> KNXProtocol::GetAvailableAdapters() const {
    // The "adapters" are gateways. Whatever discovery has already found, plus
    // the configured one so a hand-set gateway is always selectable.
    std::vector<std::string> adapters;
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        for (const auto& gw : discoveredGateways) adapters.push_back(gw.IPAddress + ":" + std::to_string(gw.Port));
    }
    const std::string configured = GetGateway();
    if (std::find(adapters.begin(), adapters.end(), configured) == adapters.end()) adapters.push_back(configured);
    return adapters;
}

bool KNXProtocol::SelectAdapter(const std::string& adapterId) {
    // "ip" or "ip:port", an IPv4 address; kept with the imported table.
    const size_t colon = adapterId.rfind(':');
    const std::string host = colon == std::string::npos ? adapterId : adapterId.substr(0, colon);
    int port = KNX_PORT;
    if (colon != std::string::npos &&
        (!SmallNumber(adapterId.substr(colon + 1), 5, port) || port == 0 || port > 65535))
        return false;
    struct in_addr parsed;
    if (host.empty() || inet_pton(AF_INET, host.c_str(), &parsed) != 1) return false;
    SetGateway(host, static_cast<uint16_t>(port));
    autoConnect = true;
    SaveGroups();
    linkCondition.notify_all();
    return true;
}

std::map<std::string, std::string> KNXProtocol::GetDiagnostics() const {
    auto diag = SmartHomeProtocolBase::GetDiagnostics();
    diag["gateway"] = GetGateway();
    diag["connected"] = connected ? "true" : "false";
    diag["routing"] = routingEnabled ? "true" : "false";
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        diag["groupAddresses"] = std::to_string(groupObjects.size());
    }
    diag["groupFile"] = GetGroupFilePath();
    diag["lastError"] = GetLastImportError();
    return diag;
}

bool KNXProtocol::FormNetwork(const std::string&) {
    // A KNX installation is wired and commissioned with ETS; nothing here can
    // create one. Saying so is more honest than returning true.
    return false;
}

bool KNXProtocol::JoinNetwork(const std::string& networkId) {
    // Joining means connecting to a gateway, which is what the id names.
    if (!networkId.empty() && !SelectAdapter(networkId)) return false;
    return Connect();
}

bool KNXProtocol::LeaveNetwork() {
    Disconnect();
    return true;
}

NetworkTopology KNXProtocol::GetTopology() const {
    // A KNX line is a bus, not a mesh: every device hangs off the gateway, and
    // there are no parent/child links to report.
    NetworkTopology topology;
    topology.NetworkId = GetGateway();
    std::lock_guard<std::mutex> lock(modelMutex);
    for (const auto& [id, model] : deviceModels) {
        NetworkNode node;
        node.NodeId = id;
        node.DeviceId = id;
        node.Depth = 1;
        node.IsRouter = false;
        topology.Nodes.push_back(node);
    }
    topology.EndDeviceCount = static_cast<int>(topology.Nodes.size());
    topology.MaxDepth = topology.Nodes.empty() ? 0 : 1;
    return topology;
}

bool KNXProtocol::StartPairing(int) {
    // Nothing to do: a KNX device is commissioned with ETS and is either in the
    // installation already or not. Reporting success would invite a caller to
    // wait for a join that can never arrive.
    return false;
}

void KNXProtocol::StopPairing() {}

SmartHomeSecurityLevel KNXProtocol::GetSecurityLevel() const {
    // Plain KNXnet/IP is unauthenticated: anything on the network segment can
    // write a group address. KNX Secure adds AES-128, and this backend does not
    // implement it, so claiming anything above Basic would be a lie a caller
    // might act on.
    return SmartHomeSecurityLevel::Basic;
}

bool KNXProtocol::LoadConfig(const std::string& path) {
    // A folder is where the imported table is kept; a file is an ETS export.
    std::error_code ec;
    if (std::filesystem::is_directory(PathFromUtf8(path), ec)) {
        SetUserPath(path);
        return true;
    }
    return ImportGroupAddresses(path);
}

bool KNXProtocol::SaveConfig(const std::string& path) {
    // The imported table: where it is kept (empty), into a folder as
    // knx-groups.json, or to the file named.
    std::error_code ec;
    if (path.empty()) return SaveGroups();
    if (std::filesystem::is_directory(PathFromUtf8(path), ec)) {
        return SaveGroupsTo(PathToUtf8(PathFromUtf8(path) / PathFromUtf8("knx-groups.json")));
    }
    return SaveGroupsTo(path);
}

// ============================================================================
// IKNXProtocol
// ============================================================================

bool KNXProtocol::ConnectTunnel(const std::string& gatewayIp, int port) {
    if (port <= 0 || port > 65535 || gatewayIp.empty()) return false;
    SetGateway(gatewayIp, static_cast<uint16_t>(port));
    return Connect();
}

bool KNXProtocol::ConnectRouting(const std::string& multicastIp) {
    if (multicastIp != KNX_MULTICAST_ADDR) return false;
    if (!initialized && !Initialize()) return false;
    EnableRouting(true);
    return routingEnabled;
}

bool KNXProtocol::SendGroupWrite(const std::string& groupAddress, const std::vector<uint8_t>& data) {
    const KNXGroupAddress address = KNXGroupAddress::FromString(groupAddress);
    return address.Raw != 0 && GroupWrite(address, data);
}

bool KNXProtocol::SendGroupRead(const std::string& groupAddress) {
    const KNXGroupAddress address = KNXGroupAddress::FromString(groupAddress);
    return address.Raw != 0 && GroupRead(address);
}

bool KNXProtocol::LoadGroupAddresses(const std::string& etsExportPath) {
    return ImportGroupAddresses(etsExportPath);
}

// ============================================================================
// FACTORY FUNCTION
// ============================================================================

std::shared_ptr<ISmartHomeProtocol> CreateKNXProtocol() {
    return std::make_shared<KNXProtocol>();
}

} // namespace SmartHome
} // namespace UltraCanvas
