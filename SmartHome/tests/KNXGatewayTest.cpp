// SmartHome/tests/KNXGatewayTest.cpp
// Runs the KNX backend against a simulated KNXnet/IP tunnelling gateway on
// 127.0.0.1. The first part reads ETS exports: the group-address CSV in
// both layouts (with a header, without one, UTF-16, Windows-1252), the
// group-address XML, and a .knxproj project with functions and rooms, as
// well as a password-protected one it cannot open. It also checks the
// datapoint types and the DPT 9 numbers. The second part imports an
// installation and checks which devices its addresses make. Then it opens
// the tunnel (a data endpoint apart from the control one, as gateways
// behind NAT answer), reads the devices' states off the "bus", and sends
// commands through the device objects, checking the exact cEMI bytes of
// each. It also covers: telegrams from the bus, a sequence number sent
// twice, an acknowledgement the gateway withholds once (the telegram is
// sent again) and twice (the tunnel is lost and opened again), a tunnel the
// gateway closes, removing a device, and the table being read back after a
// restart.
//
// Author: UltraCanvas Framework

#include "KNXImport.h"
#include "KNXProtocol.h"
#include "UltraCanvasSmartHome.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasZipPackage.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static const SocketHandle kNoSocket = INVALID_SOCKET;
static void CloseSocket(SocketHandle s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static const SocketHandle kNoSocket = -1;
static void CloseSocket(SocketHandle s) { close(s); }
#endif

using namespace UltraCanvas::SmartHome;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::UCZipPackageWriter;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void Check(bool condition, const std::string& what) {
    if (condition) std::printf("ok  %s\n", what.c_str());
    else {
        std::printf("FAIL %s\n", what.c_str());
        ++failures;
    }
    std::fflush(stdout);
}

static bool WaitFor(const std::function<bool()>& condition, int ms = 10000) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < until) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

static std::string Hex(const Bytes& bytes) {
    std::string out;
    char b[4];
    for (uint8_t v : bytes) {
        std::snprintf(b, sizeof b, "%02X ", v);
        out += b;
    }
    if (!out.empty()) out.pop_back();
    return out;
}

static uint16_t Ga(int main, int middle, int sub) {
    return static_cast<uint16_t>((main << 11) | (middle << 8) | sub);
}

// ===== IMPORT =====

static const KNXGroupObject* Find(const KNXImportResult& r, const std::string& address) {
    for (const auto& o : r.Addresses)
        if (o.Address.ToString() == address) return &o;
    return nullptr;
}

static void DatapointTypeTests() {
    int main = 0, sub = 0;
    Check(ParseKNXDatapointType("1.001", main, sub) && main == 1 && sub == 1, "DPT 1.001");
    Check(ParseKNXDatapointType("DPST-9-1", main, sub) && main == 9 && sub == 1, "DPT DPST-9-1");
    Check(ParseKNXDatapointType("DPT-5", main, sub) && main == 5 && sub == -1, "DPT DPT-5 has no subtype");
    Check(ParseKNXDatapointType("9.xxx", main, sub) && main == 9 && sub == -1, "DPT 9.xxx");
    Check(ParseKNXDatapointType("5.001 percentage (0..100%)", main, sub) && main == 5 && sub == 1,
          "DPT with its description after it");
    Check(ParseKNXDatapointType("DPST-232-600", main, sub) && main == 232 && sub == 600, "DPT 232.600");
    Check(!ParseKNXDatapointType("Switch", main, sub), "a word is no DPT");
    Check(!ParseKNXDatapointType("12abc", main, sub), "12abc is no DPT");
    Check(!ParseKNXDatapointType("", main, sub), "empty is no DPT");
    Check(KNXDatapointTypeText(1, 1) == "1.001" && KNXDatapointTypeText(9, -1) == "9", "DPT written back");

    // DPT 9: 0.01 * M * 2^E, M eleven bits two's complement.
    uint8_t high = 0, low = 0;
    KNXProtocol::EncodeFloat16(21.0f, high, low);
    Check(high == 0x0C && low == 0x1A, "21.0 is 0C 1A (" + Hex({high, low}) + ")");
    KNXProtocol::EncodeFloat16(-1.0f, high, low);
    Check(high == 0x87 && low == 0x9C, "-1.0 is 87 9C (" + Hex({high, low}) + ")");
    KNXProtocol::EncodeFloat16(0.0f, high, low);
    Check(high == 0 && low == 0, "0 is 00 00");
    Check(std::fabs(KNXProtocol::DecodeFloat16(0x0C, 0x1A) - 21.0f) < 0.001f, "0C 1A is 21.0");
    Check(std::fabs(KNXProtocol::DecodeFloat16(0x87, 0x9C) + 1.0f) < 0.001f, "87 9C is -1.0");
    for (float v : {22.5f, -30.0f, 350.08f, 0.5f, 1234.56f, -273.0f}) {
        KNXProtocol::EncodeFloat16(v, high, low);
        const float back = KNXProtocol::DecodeFloat16(high, low);
        Check(std::fabs(back - v) <= std::fabs(v) * 0.002f + 0.011f,
              "DPT 9 round trip of " + std::to_string(v) + " gives " + std::to_string(back));
    }
}

static void TextTests() {
    // "Küche" as UTF-16 LE with its mark, as UTF-16 BE, and Windows-1252.
    const std::string le("\xFF\xFE" "K\0\xFC\0" "c\0h\0e\0", 12);
    Check(KNXTextToUtf8(le) == "K\xC3\xBC" "che", "UTF-16 LE read as UTF-8");
    const std::string be("\xFE\xFF" "\0K\0\xFC" "\0c\0h\0e", 12);
    Check(KNXTextToUtf8(be) == "K\xC3\xBC" "che", "UTF-16 BE read as UTF-8");
    Check(KNXTextToUtf8("K\xFC" "che \x80") == "K\xC3\xBC" "che \xE2\x82\xAC", "Windows-1252 read as UTF-8");
    Check(KNXTextToUtf8("K\xC3\xBC" "che") == "K\xC3\xBC" "che", "UTF-8 passes through");
    Check(KNXTextToUtf8("\xEF\xBB\xBF" "abc") == "abc", "a UTF-8 mark is dropped");
    // A lead byte at the very end is not UTF-8: it is read as 1252.
    Check(KNXTextToUtf8("abc\xC3") == "abc\xC3\x83", "a cut-off sequence is Windows-1252");
}

// The 1/1 layout with its header, as ETS 5 and 6 write it.
static const char* kInstallationCsv =
    "\"Group name\";\"Address\";\"Central\";\"Unfiltered\";\"Description\";\"DatapointType\";\"Security\"\r\n"
    "\"Lighting\";\"1/-/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Kitchen\";\"1/1/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Kitchen ceiling switch\";\"1/1/1\";\"\";\"\";\"\";\"DPST-1-1\";\"Auto\"\r\n"
    "\"Kitchen ceiling status\";\"1/1/2\";\"\";\"\";\"\";\"DPST-1-1\";\"Auto\"\r\n"
    "\"Kitchen ceiling brightness\";\"1/1/3\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Kitchen ceiling brightness status\";\"1/1/4\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Kitchen ceiling colour\";\"1/1/5\";\"\";\"\";\"\";\"DPST-232-600\";\"Auto\"\r\n"
    "\"Kitchen ceiling dimming\";\"1/1/6\";\"\";\"\";\"\";\"DPST-3-7\";\"Auto\"\r\n"
    "\"Blinds\";\"2/-/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Living room\";\"2/1/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Living blind up/down\";\"2/1/1\";\"\";\"\";\"\";\"DPST-1-8\";\"Auto\"\r\n"
    "\"Living blind stop\";\"2/1/2\";\"\";\"\";\"\";\"DPST-1-7\";\"Auto\"\r\n"
    "\"Living blind position\";\"2/1/3\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Living blind position status\";\"2/1/4\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Living blind slat\";\"2/1/5\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Heating\";\"3/-/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Office\";\"3/1/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Office setpoint\";\"3/1/1\";\"\";\"\";\"\";\"DPST-9-1\";\"Auto\"\r\n"
    "\"Office setpoint status\";\"3/1/2\";\"\";\"\";\"\";\"DPST-9-1\";\"Auto\"\r\n"
    "\"Office temperature\";\"3/1/3\";\"\";\"\";\"\";\"DPST-9-1\";\"Auto\"\r\n"
    "\"Office mode\";\"3/1/4\";\"\";\"\";\"\";\"DPST-20-102\";\"Auto\"\r\n"
    "\"Office valve\";\"3/1/5\";\"\";\"\";\"\";\"DPST-5-1\";\"Auto\"\r\n"
    "\"Sensors\";\"4/-/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Hall\";\"4/1/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Hall presence\";\"4/1/1\";\"\";\"\";\"\";\"DPST-1-18\";\"Auto\"\r\n"
    "\"Front door contact\";\"4/1/2\";\"\";\"\";\"\";\"DPST-1-19\";\"Auto\"\r\n"
    "\"Hall lux\";\"4/1/3\";\"\";\"\";\"\";\"DPST-9-4\";\"Auto\"\r\n"
    "\"Smoke alarm hall\";\"4/1/4\";\"\";\"\";\"\";\"DPST-1-5\";\"Auto\"\r\n"
    "\"Sockets\";\"5/-/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Kitchen\";\"5/1/-\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
    "\"Coffee socket switch\";\"5/1/1\";\"\";\"\";\"\";\"DPST-1-1\";\"Auto\"\r\n"
    "\"Coffee socket power\";\"5/1/2\";\"\";\"\";\"\";\"DPST-14-56\";\"Auto\"\r\n"
    "\"Coffee socket energy\";\"5/1/3\";\"\";\"\";\"\";\"DPST-13-13\";\"Auto\"\r\n"
    "\"Garden light\";\"6/0/1\";\"\";\"\";\"\";\"\";\"Auto\"\r\n";

static void CsvTests() {
    KNXImportResult r = ParseKNXGroupAddressCsv(kInstallationCsv);
    Check(r.Error.empty() && r.Addresses.size() == 24,
          "1/1 CSV with a header: 24 addresses (" + std::to_string(r.Addresses.size()) + ")");
    const KNXGroupObject* o = Find(r, "1/1/3");
    Check(o && o->Name == "Kitchen ceiling brightness" && o->DptMain == 5 && o->DptSub == 1, "1/1/3 and its DPT");
    Check(o && o->MainGroup == "Lighting" && o->MiddleGroup == "Kitchen", "1/1/3 is in Lighting / Kitchen");
    o = Find(r, "6/0/1");
    Check(o && o->DptMain == 0 && o->MainGroup.empty(), "6/0/1 has no DPT and no ranges");

    // The 3/1 layout: names in three columns, numbers in three more.
    const std::string threeLevel =
        "\"Main\";\"Middle\";\"Sub\";\"Main\";\"Middle\";\"Sub\";\"Central\";\"Unfiltered\";\"Description\";"
        "\"DatapointType\";\"Security\"\r\n"
        "\"Licht\";\"\";\"\";\"1\";\"\";\"\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
        "\"\";\"K\xC3\xBC" "che\";\"\";\"1\";\"0\";\"\";\"\";\"\";\"\";\"\";\"Auto\"\r\n"
        "\"\";\"\";\"K\xC3\xBC" "che Decke Schalten\";\"1\";\"0\";\"1\";\"\";\"\";\"\";\"DPST-1-1\";\"Auto\"\r\n"
        "\"\";\"\";\"K\xC3\xBC" "che Decke R\xC3\xBC" "ckmeldung\";\"1\";\"0\";\"2\";\"\";\"\";\"Status\";"
        "\"DPST-1-1\";\"Auto\"\r\n";
    r = ParseKNXGroupAddressCsv(threeLevel);
    o = Find(r, "1/0/1");
    Check(r.Addresses.size() == 2 && o && o->Name == "K\xC3\xBC" "che Decke Schalten" && o->DptMain == 1,
          "3/1 CSV: the address and its name");
    Check(o && o->MainGroup == "Licht" && o->MiddleGroup == "K\xC3\xBC" "che", "3/1 CSV: its ranges");
    o = Find(r, "1/0/2");
    Check(o && o->Description == "Status", "3/1 CSV: the description column");

    // No header, Windows-1252, the address in the second column.
    r = ParseKNXGroupAddressCsv("K\xFC" "che Licht;1/0/1;;;;DPST-1-1;Auto\r\nBad;1/0/2;;;;DPT-5.001;Auto\r\n");
    o = Find(r, "1/0/1");
    Check(r.Addresses.size() == 2 && o && o->Name == "K\xC3\xBC" "che Licht" && o->DptMain == 1 && o->DptSub == 1,
          "header-less Windows-1252 CSV");
    o = Find(r, "1/0/2");
    Check(o && o->DptMain == 5 && o->DptSub == 1, "header-less CSV: a DPT-5.001 cell");

    // Tabs, UTF-16 LE without a mark, two-level addresses.
    const std::string tabbed = "\"Group name\"\t\"Address\"\t\"DatapointType\"\r\nPump\t2/5\tDPST-1-1\r\n";
    std::string utf16;
    for (char c : tabbed) {
        utf16 += c;
        utf16 += '\0';
    }
    r = ParseKNXGroupAddressCsv(utf16);
    Check(r.Addresses.size() == 1 && r.Addresses[0].Address.Raw == ((2 << 11) | 5) && r.Addresses[0].Name == "Pump",
          "UTF-16 tab-separated CSV with a two-level address");

    r = ParseKNXGroupAddressCsv("just some text\r\nwith no addresses\r\n");
    Check(r.Addresses.empty() && !r.Error.empty(), "a CSV without addresses says so");
    r = ParseKNXGroupAddressCsv("\"Group name\";\"Address\"\r\n\"Too big\";\"32/0/1\"\r\n\"Bad\";\"1/8/1\"\r\n"
                                "\"Zero\";\"0/0/0\"\r\n\"Ok\";\"31/7/255\"\r\n");
    Check(r.Addresses.size() == 1 && r.Addresses[0].Address.ToString() == "31/7/255",
          "addresses out of range are skipped");
}

static void XmlTests() {
    const std::string xml =
        "<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\r\n"
        "<GroupAddress-Export xmlns=\"http://knx.org/xml/ga-export/01\">\r\n"
        "  <GroupRange Name=\"Lighting\" RangeStart=\"2048\" RangeEnd=\"4095\">\r\n"
        "    <GroupRange Name=\"Hall\" RangeStart=\"2048\" RangeEnd=\"2303\">\r\n"
        "      <GroupAddress Name=\"Hall light switch\" Address=\"1/0/1\" DPTs=\"DPST-1-1\" />\r\n"
        "      <GroupAddress Name=\"Hall light brightness\" Address=\"1/0/2\" DPTs=\"DPST-5-1\" "
        "Description=\"Hall &amp; stairs &#x2013; &lt;all&gt;\" />\r\n"
        "    </GroupRange>\r\n"
        "  </GroupRange>\r\n"
        "  <GroupRange Name=\"Other\" RangeStart=\"4096\" RangeEnd=\"6143\">\r\n"
        "      <GroupAddress Name=\"Spare\" Address=\"2/0/9\" />\r\n"
        "  </GroupRange>\r\n"
        "</GroupAddress-Export>\r\n";
    KNXImportResult r = ParseKNXGroupAddressXml(xml);
    const KNXGroupObject* o = Find(r, "1/0/2");
    Check(r.Format == "xml" && r.Addresses.size() == 3, "XML export: three addresses");
    Check(o && o->Description == "Hall & stairs \xE2\x80\x93 <all>", "XML entities decoded");
    Check(o && o->MainGroup == "Lighting" && o->MiddleGroup == "Hall" && o->DptMain == 5, "XML ranges and DPT");
    o = Find(r, "2/0/9");
    Check(o && o->MainGroup == "Other" && o->MiddleGroup.empty() && o->DptMain == 0, "XML: the range closes");

    const auto models = BuildKNXDeviceModels(r.Addresses);
    Check(!models.empty() && models[0].DeviceId == "knx-1/0/1" && models[0].Category == SmartHomeDeviceCategory::Light &&
              models[0].Roles.count(KNXRole::Brightness) && models[0].Name == "Hall light",
          "XML: switch and brightness are one light, Hall light");
}

static const char* kProjectXml =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
    "<KNX xmlns=\"http://knx.org/xml/project/21\" CreatedBy=\"ETS6\">\r\n"
    " <Project Id=\"P-0123\">\r\n"
    "  <Installations><Installation Name=\"\" InstallationId=\"0\">\r\n"
    "   <Locations>\r\n"
    "    <Space Type=\"Building\" Id=\"P-0123-0_BP-1\" Name=\"House\">\r\n"
    "     <Space Type=\"Floor\" Id=\"P-0123-0_BP-2\" Name=\"Ground floor\">\r\n"
    "      <Space Type=\"Room\" Id=\"P-0123-0_BP-3\" Name=\"Living room\">\r\n"
    "       <Function Id=\"P-0123-0_F-1\" Name=\"Reading lamp\" Type=\"FT-1\">\r\n"
    "        <GroupAddressRef Id=\"P-0123-0_F-1_GR-1\" RefId=\"P-0123-0_GA-1\" Role=\"SwitchOnOff\" />\r\n"
    "        <GroupAddressRef Id=\"P-0123-0_F-1_GR-2\" RefId=\"P-0123-0_GA-2\" Role=\"InfoOnOff\" />\r\n"
    "       </Function>\r\n"
    "      </Space>\r\n"
    "     </Space>\r\n"
    "    </Space>\r\n"
    "   </Locations>\r\n"
    "   <GroupAddresses><GroupRanges>\r\n"
    "    <GroupRange Id=\"P-0123-0_GR-1\" RangeStart=\"2048\" RangeEnd=\"4095\" Name=\"Lights\">\r\n"
    "     <GroupRange Id=\"P-0123-0_GR-2\" RangeStart=\"2048\" RangeEnd=\"2303\" Name=\"Ground\">\r\n"
    "      <GroupAddress Id=\"P-0123-0_GA-1\" Address=\"2049\" Name=\"GA one\" DatapointType=\"DPST-1-1\" />\r\n"
    "      <GroupAddress Id=\"P-0123-0_GA-2\" Address=\"2050\" Name=\"GA two status\" "
    "DatapointType=\"DPST-1-1\" />\r\n"
    "      <GroupAddress Id=\"P-0123-0_GA-3\" Address=\"2051\" Name=\"Loose switch\" DatapointType=\"DPST-1-1\" />\r\n"
    "     </GroupRange>\r\n"
    "    </GroupRange>\r\n"
    "   </GroupRanges></GroupAddresses>\r\n"
    "  </Installation></Installations>\r\n"
    " </Project>\r\n"
    "</KNX>\r\n";

static bool WriteFile(const std::filesystem::path& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

static std::string Zip(const std::vector<std::pair<std::string, std::string>>& entries) {
    UCZipPackageWriter zip;
    if (!zip.OpenInMemory()) return std::string();
    for (const auto& [name, data] : entries) zip.AddEntry(name, data);
    if (!zip.Finalize()) return std::string();
    const std::vector<uint8_t> bytes = zip.TakeBytes();
    return std::string(bytes.begin(), bytes.end());
}

static void ProjectTests(const std::filesystem::path& folder) {
    // ETS 5: P-xxxx/0.xml in the archive.
    const auto plain = folder / "plain.knxproj";
    WriteFile(plain, Zip({{"knx_master.xml", "<KNX/>"}, {"P-0123/project.xml", "<KNX/>"}, {"P-0123/0.xml", kProjectXml}}));
    KNXImportResult r = ImportKNXGroupAddresses(PathToUtf8(plain));
    const KNXGroupObject* o = Find(r, "1/0/1");
    Check(r.Error.empty() && r.Format == "knxproj" && r.Addresses.size() == 3, "knxproj: three addresses");
    Check(o && o->Name == "GA one" && o->FunctionId == "P-0123-0_F-1" && o->FunctionName == "Reading lamp",
          "knxproj: a raw address and its function");
    Check(o && o->Room == "Living room" && o->Floor == "Ground floor", "knxproj: the function's room and floor");
    Check(o && o->MainGroup == "Lights" && o->MiddleGroup == "Ground", "knxproj: the ranges");
    o = Find(r, "1/0/3");
    Check(o && o->FunctionId.empty(), "knxproj: an address in no function");

    const auto models = BuildKNXDeviceModels(r.Addresses);
    const KNXDeviceModel* lamp = nullptr;
    for (const auto& m : models)
        if (m.DeviceId == "knx-1/0/1") lamp = &m;
    Check(models.size() == 2 && lamp && lamp->Name == "Reading lamp" && lamp->Room == "Living room" &&
              lamp->Roles.count(KNXRole::Switch) && lamp->Roles.count(KNXRole::SwitchState) &&
              lamp->Category == SmartHomeDeviceCategory::Light,
          "knxproj: the function is one light named for it, in its room");

    // ETS 6: P-xxxx.zip inside; this one plain, the next one with a password.
    const auto nested = folder / "nested.knxproj";
    WriteFile(nested, Zip({{"knx_master.xml", "<KNX/>"}, {"P-0123.zip", Zip({{"0.xml", kProjectXml}})}}));
    r = ImportKNXGroupAddresses(PathToUtf8(nested));
    Check(r.Error.empty() && r.Addresses.size() == 3, "knxproj with the project in P-xxxx.zip");

    const auto locked = folder / "locked.knxproj";
    WriteFile(locked, Zip({{"knx_master.xml", "<KNX/>"}, {"P-0123.zip", "this is not a readable archive"}}));
    r = ImportKNXGroupAddresses(PathToUtf8(locked));
    Check(r.Addresses.empty() && r.Error.find("password") != std::string::npos,
          "a protected project says it has a password");

    const auto other = folder / "other.zip";
    WriteFile(other, Zip({{"readme.txt", "hello"}}));
    r = ImportKNXGroupAddresses(PathToUtf8(other));
    Check(r.Addresses.empty() && !r.Error.empty(), "a ZIP that is no project says so");

    r = ImportKNXGroupAddresses(PathToUtf8(folder / "missing.csv"));
    Check(r.Addresses.empty() && !r.Error.empty(), "a missing file says so");
}

// ===== A KNXNET/IP GATEWAY =====

struct BusValue {
    Bytes data;
    bool shortData = false;
};

class FakeGateway {
public:
    std::mutex lock;
    uint16_t controlPort = 0, dataPort = 0;
    uint8_t channel = 0x15;
    int connects = 0, connectionStates = 0, disconnectsFromClient = 0, disconnectResponses = 0;
    Bytes lastConnectBody;
    struct Request {
        uint8_t sequence;
        Bytes cemi;
    };
    std::vector<Request> requests;
    std::map<uint8_t, int> acksFromClient;
    std::map<uint16_t, BusValue> bus;   // what a read of an address answers
    int withholdAcks = 0;

    bool Start() {
        control = Open(controlPort);
        data = Open(dataPort);
        if (control == kNoSocket || data == kNoSocket) return false;
        running = true;
        thread = std::thread([this] { Loop(); });
        return true;
    }

    void Stop() {
        running = false;
        if (thread.joinable()) thread.join();
        if (control != kNoSocket) CloseSocket(control);
        if (data != kNoSocket) CloseSocket(data);
        control = data = kNoSocket;
    }

    // A telegram on the bus, as the gateway passes it on: L_Data.ind.
    // Returns the sequence number it went with.
    uint8_t Indication(uint16_t ga, const Bytes& value, bool shortData, uint8_t apci = 0x80, int sequence = -1) {
        Bytes cemi = {0x29, 0x00, 0xBC, 0xE0, 0x11, 0x05, static_cast<uint8_t>(ga >> 8), static_cast<uint8_t>(ga)};
        if (shortData) {
            cemi.push_back(0x01);
            cemi.push_back(0x00);
            cemi.push_back(static_cast<uint8_t>(apci | (value.empty() ? 0 : (value[0] & 0x3F))));
        } else {
            cemi.push_back(static_cast<uint8_t>(value.size() + 1));
            cemi.push_back(0x00);
            cemi.push_back(apci);
            cemi.insert(cemi.end(), value.begin(), value.end());
        }
        uint8_t seq = 0;
        {
            std::lock_guard<std::mutex> g(lock);
            seq = sequence >= 0 ? static_cast<uint8_t>(sequence) : outSequence++;
        }
        SendTunnel(seq, cemi);
        return seq;
    }

    void CloseTunnel() {
        sockaddr_in to{};
        {
            std::lock_guard<std::mutex> g(lock);
            to = client;
        }
        Send(control, to, 0x0209, {channel, 0x00, 0x08, 0x01, 127, 0, 0, 1,
                                   static_cast<uint8_t>(controlPort >> 8), static_cast<uint8_t>(controlPort)});
    }

    // The writes the client sent to an address, oldest first.
    std::vector<Bytes> WritesTo(uint16_t ga) {
        std::lock_guard<std::mutex> g(lock);
        std::vector<Bytes> out;
        for (const auto& r : requests)
            if (r.cemi.size() >= 11 && ((r.cemi[6] << 8) | r.cemi[7]) == ga && (r.cemi[10] & 0xC0) == 0x80)
                out.push_back(r.cemi);
        return out;
    }

    size_t RequestCount() {
        std::lock_guard<std::mutex> g(lock);
        return requests.size();
    }

private:
    SocketHandle control = kNoSocket, data = kNoSocket;
    std::thread thread;
    std::atomic<bool> running{false};
    sockaddr_in client{};
    uint8_t outSequence = 0;

    static SocketHandle Open(uint16_t& port) {
        SocketHandle s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == kNoSocket) return s;
        sockaddr_in at{};
        at.sin_family = AF_INET;
        at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        at.sin_port = 0;
        socklen_t length = sizeof at;
        if (bind(s, reinterpret_cast<sockaddr*>(&at), sizeof at) != 0 ||
            getsockname(s, reinterpret_cast<sockaddr*>(&at), &length) != 0) {
            CloseSocket(s);
            return kNoSocket;
        }
        port = ntohs(at.sin_port);
        return s;
    }

    void Send(SocketHandle s, const sockaddr_in& to, uint16_t service, const Bytes& body) {
        const auto total = static_cast<uint16_t>(6 + body.size());
        Bytes frame = {0x06, 0x10, static_cast<uint8_t>(service >> 8), static_cast<uint8_t>(service),
                       static_cast<uint8_t>(total >> 8), static_cast<uint8_t>(total)};
        frame.insert(frame.end(), body.begin(), body.end());
        sendto(s, reinterpret_cast<const char*>(frame.data()), static_cast<int>(frame.size()), 0,
               reinterpret_cast<const sockaddr*>(&to), sizeof to);
    }

    void SendTunnel(uint8_t sequence, const Bytes& cemi) {
        Bytes body = {0x04, channel, sequence, 0x00};
        body.insert(body.end(), cemi.begin(), cemi.end());
        sockaddr_in to{};
        {
            std::lock_guard<std::mutex> g(lock);
            to = client;
        }
        Send(data, to, 0x0420, body);
    }

    void Loop() {
        Bytes buffer(1024);
        while (running) {
            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(control, &readable);
            FD_SET(data, &readable);
            timeval wait{0, 50000};
            const int highest = static_cast<int>(std::max(control, data));
            if (select(highest + 1, &readable, nullptr, nullptr, &wait) <= 0) continue;
            for (SocketHandle s : {control, data}) {
                if (!FD_ISSET(s, &readable)) continue;
                sockaddr_in from{};
                socklen_t length = sizeof from;
                const auto n = recvfrom(s, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0,
                                        reinterpret_cast<sockaddr*>(&from), &length);
                if (n < 6) continue;
                Handle(s, from, Bytes(buffer.begin(), buffer.begin() + n));
            }
        }
    }

    void Handle(SocketHandle s, const sockaddr_in& from, const Bytes& frame) {
        const uint16_t service = static_cast<uint16_t>((frame[2] << 8) | frame[3]);
        const Bytes body(frame.begin() + 6, frame.end());
        switch (service) {
            case 0x0205: {   // CONNECT_REQUEST
                {
                    std::lock_guard<std::mutex> g(lock);
                    ++connects;
                    lastConnectBody = body;
                    client = from;
                    outSequence = 0;
                    ++channel;
                }
                // The data endpoint is another port: requests go there, not
                // to the control endpoint. The tunnel's address is 1.1.10.
                Send(s, from, 0x0206, {channel, 0x00, 0x08, 0x01, 127, 0, 0, 1, static_cast<uint8_t>(dataPort >> 8),
                                       static_cast<uint8_t>(dataPort), 0x04, 0x04, 0x11, 0x0A});
                break;
            }
            case 0x0207:   // CONNECTIONSTATE_REQUEST
                {
                    std::lock_guard<std::mutex> g(lock);
                    ++connectionStates;
                }
                Send(s, from, 0x0208, {channel, 0x00});
                break;
            case 0x0209:   // DISCONNECT_REQUEST
                {
                    std::lock_guard<std::mutex> g(lock);
                    ++disconnectsFromClient;
                }
                Send(s, from, 0x020A, {channel, 0x00});
                break;
            case 0x020A: {   // DISCONNECT_RESPONSE, to ours
                std::lock_guard<std::mutex> g(lock);
                ++disconnectResponses;
                break;
            }
            case 0x0420: {   // TUNNELING_REQUEST
                if (body.size() < 4 + 11 || body[1] != channel) break;
                const uint8_t sequence = body[2];
                const Bytes cemi(body.begin() + 4, body.end());
                bool ack = true;
                {
                    std::lock_guard<std::mutex> g(lock);
                    requests.push_back({sequence, cemi});
                    if (withholdAcks > 0) {
                        --withholdAcks;
                        ack = false;
                    }
                }
                if (!ack) break;
                Send(s, from, 0x0421, {0x04, channel, sequence, 0x00});
                // What a gateway does next: confirms the telegram went out,
                // and the device answers a read.
                Bytes con = cemi;
                con[0] = 0x2E;
                SendTunnel(NextSequence(), con);
                const uint16_t ga = static_cast<uint16_t>((cemi[6] << 8) | cemi[7]);
                const bool read = cemi[8] == 1 && (cemi[10] & 0xC0) == 0x00;
                BusValue answer;
                bool known = false;
                {
                    std::lock_guard<std::mutex> g(lock);
                    auto it = bus.find(ga);
                    if (read && it != bus.end()) {
                        answer = it->second;
                        known = true;
                    }
                }
                if (known) Indication(ga, answer.data, answer.shortData, 0x40);
                break;
            }
            case 0x0421:   // TUNNELING_ACK, to one of ours
                if (body.size() >= 3) {
                    std::lock_guard<std::mutex> g(lock);
                    ++acksFromClient[body[2]];
                }
                break;
            default: break;
        }
    }

    uint8_t NextSequence() {
        std::lock_guard<std::mutex> g(lock);
        return outSequence++;
    }
};

static Bytes Request(uint16_t ga, const Bytes& apduAfterTpci) {
    Bytes cemi = {0x11, 0x00, 0xBC, 0xE0, 0x00, 0x00, static_cast<uint8_t>(ga >> 8), static_cast<uint8_t>(ga),
                  static_cast<uint8_t>(apduAfterTpci.size()), 0x00};
    cemi.insert(cemi.end(), apduAfterTpci.begin(), apduAfterTpci.end());
    return cemi;
}

static bool LastWriteIs(FakeGateway& gw, uint16_t ga, const Bytes& expected, const std::string& what) {
    bool ok = WaitFor([&] {
        const auto writes = gw.WritesTo(ga);
        return !writes.empty() && writes.back() == expected;
    }, 3000);
    const auto writes = gw.WritesTo(ga);
    Check(ok, what + ": " + (writes.empty() ? std::string("nothing sent") : Hex(writes.back())) + " (want " +
                  Hex(expected) + ")");
    return ok;
}

// Until the client has sent nothing for half a second: the reads after a
// (re)connection are done.
static void Quiet(FakeGateway& gw) {
    size_t before = static_cast<size_t>(-1);
    for (int i = 0; i < 40; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        const size_t now = gw.RequestCount();
        if (now == before) return;
        before = now;
    }
}

template <typename T>
static std::shared_ptr<T> Device(KNXProtocol& knx, const std::string& id) {
    return std::dynamic_pointer_cast<T>(knx.GetDevice(id));
}

static void GatewayTests(const std::filesystem::path& folder) {
    FakeGateway gw;
    if (!gw.Start()) {
        Check(false, "the fake gateway opens its sockets");
        return;
    }
    {
        std::lock_guard<std::mutex> g(gw.lock);
        uint8_t h = 0, l = 0;
        gw.bus[Ga(1, 1, 2)] = {{1}, true};
        gw.bus[Ga(1, 1, 4)] = {{128}, false};
        gw.bus[Ga(1, 1, 5)] = {{0x10, 0x20, 0x30}, false};
        gw.bus[Ga(2, 1, 4)] = {{64}, false};
        gw.bus[Ga(2, 1, 5)] = {{255}, false};
        gw.bus[Ga(3, 1, 2)] = {{0x0C, 0x1A}, false};
        KNXProtocol::EncodeFloat16(20.5f, h, l);
        gw.bus[Ga(3, 1, 3)] = {{h, l}, false};
        gw.bus[Ga(3, 1, 4)] = {{1}, false};
        gw.bus[Ga(3, 1, 5)] = {{77}, false};
        gw.bus[Ga(4, 1, 1)] = {{1}, true};
        gw.bus[Ga(4, 1, 2)] = {{1}, true};
        KNXProtocol::EncodeFloat16(350.0f, h, l);
        gw.bus[Ga(4, 1, 3)] = {{h, l}, false};
        gw.bus[Ga(4, 1, 4)] = {{0}, true};
        uint8_t f[4];
        KNXProtocol::EncodeFloat32(120.5f, f);
        gw.bus[Ga(5, 1, 2)] = {{f[0], f[1], f[2], f[3]}, false};
        gw.bus[Ga(5, 1, 3)] = {{0, 0, 0, 42}, false};
        gw.bus[Ga(5, 1, 1)] = {{0}, true};
        gw.bus[Ga(6, 0, 1)] = {{0}, true};
    }

    const auto csv = folder / "installation.csv";
    WriteFile(csv, kInstallationCsv);

    std::mutex eventsLock;
    std::map<std::string, int> updates;
    std::vector<std::string> left;
    std::vector<std::pair<bool, std::string>> connections;
    std::atomic<int> telegrams{0};

    {
        KNXProtocol knx;
        knx.SetUserPath(PathToUtf8(folder));
        knx.SetOnDeviceUpdate([&](const std::string& id) {
            std::lock_guard<std::mutex> g(eventsLock);
            ++updates[id];
        });
        knx.SetOnDeviceLeave([&](const std::string& id) {
            std::lock_guard<std::mutex> g(eventsLock);
            left.push_back(id);
        });
        knx.SetOnConnection([&](bool up, const std::string& why) {
            std::lock_guard<std::mutex> g(eventsLock);
            connections.push_back({up, why});
        });
        knx.SetOnTelegram([&](const KNXTelegram&) { ++telegrams; });
        Check(knx.Initialize(), "the protocol starts");
        Check(knx.GetPairedDevices().empty(), "no devices before an import");

        Check(knx.LoadConfig(PathToUtf8(csv)) && knx.GetLastImportError().empty(), "the CSV is imported");
        const auto devices = knx.GetPairedDevices();
        std::map<std::string, SmartHomeDeviceInfo> byId;
        for (const auto& d : devices) byId[d.DeviceId] = d;
        Check(devices.size() == 9, "nine devices (" + std::to_string(devices.size()) + ")");
        auto is = [&](const char* id, SmartHomeDeviceCategory category, const char* name) {
            auto it = byId.find(id);
            Check(it != byId.end() && it->second.Category == category && it->second.Name == name,
                  std::string(id) + " is " + name +
                      (it == byId.end() ? std::string(" (missing)") : " (" + it->second.Name + ")"));
        };
        is("knx-1/1/1", SmartHomeDeviceCategory::Light, "Kitchen ceiling");
        is("knx-2/1/1", SmartHomeDeviceCategory::Blind, "Living blind");
        is("knx-3/1/1", SmartHomeDeviceCategory::Thermostat, "Office");
        is("knx-4/1/1", SmartHomeDeviceCategory::Sensor, "Hall presence");
        is("knx-4/1/2", SmartHomeDeviceCategory::Sensor, "Front door contact");
        is("knx-4/1/3", SmartHomeDeviceCategory::Sensor, "Hall lux");
        is("knx-4/1/4", SmartHomeDeviceCategory::Sensor, "Smoke alarm hall");
        is("knx-5/1/1", SmartHomeDeviceCategory::Plug, "Coffee socket");
        is("knx-6/0/1", SmartHomeDeviceCategory::Light, "Garden light");
        Check(knx.HasRole("knx-1/1/1", KNXRole::Dimming) && knx.HasRole("knx-1/1/1", KNXRole::BrightnessState) &&
                  knx.HasRole("knx-1/1/1", KNXRole::Colour),
              "the kitchen light has dimming, a brightness status and colour");
        Check(knx.HasRole("knx-3/1/1", KNXRole::Temperature) && knx.HasRole("knx-3/1/1", KNXRole::Heating),
              "the office thermostat has its temperature and valve");
        Check(knx.HasRole("knx-5/1/1", KNXRole::Power) && knx.HasRole("knx-5/1/1", KNXRole::Energy),
              "the socket has its power and energy");
        int main = 0, sub = 0;
        Check(knx.GetRoleDatapointType("knx-6/0/1", KNXRole::Switch, main, sub) && main == 1 && sub == 1,
              "the untyped garden light is taken as 1.001");

        auto light = Device<ISmartLight>(knx, "knx-1/1/1");
        auto blind = Device<ISmartBlind>(knx, "knx-2/1/1");
        auto thermostat = Device<ISmartThermostat>(knx, "knx-3/1/1");
        auto presence = Device<ISmartSensor>(knx, "knx-4/1/1");
        auto contact = Device<ISmartSensor>(knx, "knx-4/1/2");
        auto lux = Device<ISmartSensor>(knx, "knx-4/1/3");
        auto smoke = Device<ISmartSensor>(knx, "knx-4/1/4");
        auto plug = Device<ISmartSwitch>(knx, "knx-5/1/1");
        Check(light && blind && thermostat && presence && contact && lux && smoke && plug,
              "every device has an object of its kind");
        if (!(light && blind && thermostat && presence && contact && lux && smoke && plug)) {
            gw.Stop();
            return;
        }
        Check(light->SupportsDimming() && light->SupportsColor() && !light->SupportsColorTemperature(),
              "the light says what it supports");
        Check(!light->TurnOn(), "nothing is sent before the tunnel is open");

        // The tunnel.
        knx.SetGateway("127.0.0.1", gw.controlPort);
        Check(WaitFor([&] { return knx.IsConnected(); }), "the tunnel opens");
        {
            std::lock_guard<std::mutex> g(gw.lock);
            const Bytes& body = gw.lastConnectBody;
            Check(body.size() == 20 && body[0] == 0x08 && body[1] == 0x01 && body[16] == 0x04 && body[17] == 0x04 &&
                      body[18] == 0x02,
                  "CONNECT_REQUEST: two HPAIs and a tunnel on the link layer");
        }

        // What the devices hold, read off the bus.
        Check(WaitFor([&] {
                  return light->IsOn() && thermostat->GetMode() == "heat" && plug->GetEnergyUsage() > 41.0f &&
                         lux->GetValue() > 300.0f && contact->IsTriggered() && blind->GetPosition() == 75;
              }),
              "the devices' states are read from the bus");
        Check(light->GetBrightness() == 128, "brightness 128 (" + std::to_string(light->GetBrightness()) + ")");
        uint8_t r = 0, g = 0, b = 0;
        light->GetColorRGB(r, g, b);
        Check(r == 0x10 && g == 0x20 && b == 0x30, "colour 10 20 30");
        Check(blind->GetTilt() == 0, "tilt 0 (slats closed)");
        Check(std::fabs(thermostat->GetTargetTemperature() - 21.0f) < 0.01f &&
                  std::fabs(thermostat->GetCurrentTemperature() - 20.5f) < 0.01f,
              "setpoint 21.0, temperature 20.5");
        Check(thermostat->IsRunning(), "the valve is open: heating");
        Check(presence->GetSensorType() == SmartHomeSensorType::Motion && presence->IsTriggered(), "presence");
        Check(contact->GetSensorType() == SmartHomeSensorType::Contact, "the door contact is a contact");
        Check(lux->GetSensorType() == SmartHomeSensorType::Light && lux->GetUnit() == "lx" &&
                  std::fabs(lux->GetValue() - 350.0f) < 1.0f,
              "350 lx (" + std::to_string(lux->GetValue()) + ")");
        Check(smoke->GetSensorType() == SmartHomeSensorType::Smoke && !smoke->IsTriggered(), "smoke alarm, quiet");
        Check(!plug->IsOn() && std::fabs(plug->GetPower() - 120.5f) < 0.01f &&
                  std::fabs(plug->GetEnergyUsage() - 42.0f) < 0.01f,
              "socket off, 120.5 W, 42 kWh");
        {
            const SmartHomeDeviceInfo info = knx.GetKNXDeviceInfo("knx-1/1/1");
            Check(info.Reachable && info.State == SmartHomeDeviceState::Online, "the light is online");
        }
        {
            std::lock_guard<std::mutex> lock(eventsLock);
            Check(updates["knx-1/1/1"] > 0 && updates["knx-3/1/1"] > 0, "the home was told of the new states");
            Check(!connections.empty() && connections.back().first, "the connection callback said connected");
        }
        // The reads are done before the commands' bytes are checked.
        Quiet(gw);

        // Commands, and the exact telegrams they make.
        Check(light->TurnOff(), "light off");
        LastWriteIs(gw, Ga(1, 1, 1), Request(Ga(1, 1, 1), {0x80}), "off is 1.001 0 in the APCI");
        Check(!light->IsOn(), "the light reads off at once");
        Check(light->TurnOn(), "light on");
        LastWriteIs(gw, Ga(1, 1, 1), Request(Ga(1, 1, 1), {0x81}), "on is 1.001 1 in the APCI");
        Check(light->SetBrightness(128), "brightness 128");
        LastWriteIs(gw, Ga(1, 1, 3), Request(Ga(1, 1, 3), {0x80, 0x80}), "brightness is one byte after the APCI");
        Check(light->SetColorRGB(255, 128, 0), "colour");
        LastWriteIs(gw, Ga(1, 1, 5), Request(Ga(1, 1, 5), {0x80, 0xFF, 0x80, 0x00}), "colour is 232.600 r g b");
        Check(light->ExecuteCommand("dim", {{"direction", "up"}, {"step", "3"}}), "dim up");
        LastWriteIs(gw, Ga(1, 1, 6), Request(Ga(1, 1, 6), {0x8B}), "dim up is 3.007 1011 in the APCI");
        Check(blind->SetPosition(75), "blind to 75 % open");
        LastWriteIs(gw, Ga(2, 1, 3), Request(Ga(2, 1, 3), {0x80, 0x40}), "75 % open is 25 % down: 0x40");
        Check(blind->Open(), "blind up");
        LastWriteIs(gw, Ga(2, 1, 1), Request(Ga(2, 1, 1), {0x80}), "up is 1.008 0");
        Check(blind->Stop(), "blind stop");
        LastWriteIs(gw, Ga(2, 1, 2), Request(Ga(2, 1, 2), {0x81}), "stop is 1.007 1");
        Check(blind->SetTilt(50), "slats half");
        LastWriteIs(gw, Ga(2, 1, 5), Request(Ga(2, 1, 5), {0x80, 0x80}), "slats half is 0x80");
        Check(thermostat->SetTargetTemperature(22.5f), "setpoint 22.5");
        LastWriteIs(gw, Ga(3, 1, 1), Request(Ga(3, 1, 1), {0x80, 0x0C, 0x65}), "22.5 is 9.001 0C 65");
        Check(thermostat->SetMode("eco"), "mode eco");
        LastWriteIs(gw, Ga(3, 1, 4), Request(Ga(3, 1, 4), {0x80, 0x03}), "eco is 20.102 economy, 3");
        Check(thermostat->GetMode() == "eco", "the thermostat reads eco");
        Check(!thermostat->SetMode("sideways"), "an unknown mode is refused");
        Check(plug->TurnOn(), "socket on");
        LastWriteIs(gw, Ga(5, 1, 1), Request(Ga(5, 1, 1), {0x81}), "socket on");
        Check(plug->IsOn(), "the socket reads on");
        Check(!blind->ExecuteCommand("setPosition", {{"position", "abc"}}), "a bad position is refused");
        Check(knx.SendCommand("knx-3/1/1", "setTargetTemp", {{"temperature", "1e9"}}) == false,
              "a setpoint out of range is refused");
        Check(knx.SendGroupWrite("1/1/1", {0}), "a raw group write");
        Check(knx.SendGroupRead("1/1/2"), "a raw group read");
        Check(!knx.SendGroupWrite("not an address", {0}), "a bad address is refused");

        // An acknowledgement withheld once: the request is sent again, the
        // same sequence number, and that is enough.
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            gw.withholdAcks = 1;
        }
        const size_t sent = gw.WritesTo(Ga(1, 1, 1)).size();
        Check(light->TurnOff(), "a lost acknowledgement: the telegram is sent again");
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            const size_t n = gw.requests.size();
            Check(n >= 2 && gw.requests[n - 1].sequence == gw.requests[n - 2].sequence &&
                      gw.requests[n - 1].cemi == gw.requests[n - 2].cemi,
                  "the second try has the same sequence number");
        }
        Check(gw.WritesTo(Ga(1, 1, 1)).size() == sent + 2, "sent exactly twice");

        // Telegrams from the bus.
        gw.Indication(Ga(1, 1, 2), {1}, true);
        Check(WaitFor([&] { return light->IsOn(); }, 3000), "the light's status from the bus says on");
        gw.Indication(Ga(4, 1, 4), {1}, true);
        Check(WaitFor([&] { return smoke->IsTriggered(); }, 3000), "the smoke alarm goes off");
        Check(telegrams.load() > 0, "the telegram callback hears the bus");

        // Twice lost: the tunnel is broken and opened again.
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            gw.withholdAcks = 2;
        }
        Check(!plug->TurnOff(), "two lost acknowledgements: the command fails");
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.connects >= 2;
              }, 8000) &&
                  WaitFor([&] { return knx.IsConnected(); }),
              "the tunnel is opened again");
        {
            std::lock_guard<std::mutex> lock(eventsLock);
            bool down = false;
            for (const auto& c : connections) down = down || !c.first;
            Check(down, "the connection callback said it was lost");
        }

        // A sequence number seen twice is acknowledged twice and acted on
        // once; one out of order is dropped.
        Quiet(gw);
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            gw.acksFromClient.clear();
        }
        const uint8_t ownSeq = gw.Indication(Ga(4, 1, 4), {0}, true);   // the alarm stops
        Check(WaitFor([&] { return !smoke->IsTriggered(); }, 3000), "the alarm stops");
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.acksFromClient[ownSeq] >= 1;
              }, 3000),
              "a telegram from the bus is acknowledged");
        gw.Indication(Ga(4, 1, 4), {1}, true, 0x80, ownSeq);   // the same number again
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.acksFromClient[ownSeq] >= 2;
              }, 3000),
              "a repeated sequence number is acknowledged again");
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        Check(!smoke->IsTriggered(), "and not acted on");
        gw.Indication(Ga(4, 1, 4), {1}, true, 0x80, static_cast<uint8_t>(ownSeq + 5));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            const bool acked = gw.acksFromClient.count(static_cast<uint8_t>(ownSeq + 5)) != 0;
            const bool triggered = smoke->IsTriggered();
            Check(!acked && !triggered, "one out of order is dropped (sequence " + std::to_string(ownSeq + 5) +
                                            (acked ? ", acknowledged" : "") + (triggered ? ", acted on" : "") + ")");
        }

        // The gateway closes the tunnel: answered, and opened again.
        int connectsBefore = 0;
        {
            std::lock_guard<std::mutex> lock(gw.lock);
            connectsBefore = gw.connects;
        }
        gw.CloseTunnel();
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.disconnectResponses >= 1;
              }, 3000),
              "the client answers the gateway's DISCONNECT_REQUEST");
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.connects > connectsBefore;
              }, 8000) &&
                  WaitFor([&] { return knx.IsConnected(); }),
              "and opens the tunnel again");

        // A name, a device removed, and what is kept.
        Check(knx.SetDeviceName("knx-1/1/1", "Kitchen pendant") && light->GetName() == "Kitchen pendant",
              "a device renamed");
        Check(knx.RemoveDevice("knx-6/0/1") && !knx.GetDevice("knx-6/0/1"), "the garden light removed");
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(eventsLock);
                  return std::find(left.begin(), left.end(), "knx-6/0/1") != left.end();
              }, 3000),
              "the home is told it left");

        knx.Disconnect();
        Check(WaitFor([&] {
                  std::lock_guard<std::mutex> lock(gw.lock);
                  return gw.disconnectsFromClient >= 1;
              }, 3000) &&
                  !knx.IsConnected(),
              "Disconnect closes the tunnel");
        knx.Shutdown();
    }

    // The table as it was kept.
    std::string kept;
    {
        std::ifstream in(folder / "knx-groups.json", std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        kept = text.str();
    }
    Check(kept.find("\"Kitchen pendant\"") != std::string::npos, "the name is in knx-groups.json");
    Check(kept.find("\"6/0/1\"") == std::string::npos, "the removed device's address is not");
    Check(kept.find("\"5.001\"") != std::string::npos && kept.find("\"Lighting\"") != std::string::npos,
          "DPTs and ranges are kept");

    {
        KNXProtocol again;
        again.SetUserPath(PathToUtf8(folder));
        Check(again.Initialize(), "a restart");
        Check(again.GetPairedDevices().size() == 8, "eight devices from the kept table");
        Check(!again.SelectAdapter("gateway.local") && !again.SelectAdapter("127.0.0.1:99999") &&
                  !again.SelectAdapter(""),
              "a gateway that is no IPv4 address and port is refused");
        Check(!again.LoadConfig(PathToUtf8(folder / "missing.csv")) &&
                  !again.GetDiagnostics()["lastError"].empty(),
              "a failed import says why in the diagnostics");
        Check(again.GetDiagnostics()["groupAddresses"] == "23", "23 group addresses kept");
        auto light = Device<ISmartLight>(again, "knx-1/1/1");
        Check(light && light->GetName() == "Kitchen pendant" && light->SupportsColor(),
              "the light is back with its name and colour");
        Check(WaitFor([&] { return again.IsConnected(); }), "the gateway named by hand is kept and used again");
        again.Shutdown();
    }
    gw.Stop();
}

// The same through the facade, as SmartHome Center does it: an import that
// starts KNX, the devices joining the home, a gateway named by hand, and a
// command from the facade going out on the bus.
static void FacadeTests(const std::filesystem::path& folder) {
    FakeGateway gw;
    if (!gw.Start()) {
        Check(false, "the fake gateway opens its sockets (facade)");
        return;
    }
    const auto home = folder / "facade";
    std::error_code ec;
    std::filesystem::create_directories(home, ec);
    auto& api = SmartHomeAPI::Instance();
    Check(api.Initialize(), "the facade starts");
    auto knx = std::make_shared<KNXProtocol>();
    knx->SetUserPath(PathToUtf8(home));
    Check(api.RegisterProtocol(SmartHomeProtocolType::KNX, knx), "a KNX backend registered");

    std::string why;
    Check(!api.ImportProtocolSetup(SmartHomeProtocolType::KNX, PathToUtf8(home / "missing.csv"), &why) &&
              why.find("cannot") != std::string::npos,
          "a failed import says why (" + why + ")");
    Check(api.ImportProtocolSetup(SmartHomeProtocolType::KNX, PathToUtf8(folder / "installation.csv"), &why),
          "the import through the facade");
    Check(api.IsProtocolEnabled(SmartHomeProtocolType::KNX), "and KNX is on");
    Check(api.GetDevicesByProtocol(SmartHomeProtocolType::KNX).size() == 9, "nine KNX devices in the home");
    Check(api.GetDevice("knx-2/1/1").Category == SmartHomeDeviceCategory::Blind, "the blind is a blind");

    Check(!api.SelectProtocolAdapter(SmartHomeProtocolType::KNX, "gateway.local"), "a gateway by name is refused");
    Check(api.SelectProtocolAdapter(SmartHomeProtocolType::KNX, "127.0.0.1:" + std::to_string(gw.controlPort)),
          "a gateway named by hand");
    Check(WaitFor([&] { return knx->IsConnected(); }), "and the tunnel opens");
    Quiet(gw);
    SmartHomeLightState on;
    on.On = true;
    on.Brightness = 51;
    Check(api.SetLightState("knx-1/1/1", on) && api.WaitForCommands(), "a light state from the facade");
    LastWriteIs(gw, Ga(1, 1, 3), Request(Ga(1, 1, 3), {0x80, 51}), "brightness 51 of 255 goes out as 51");
    Check(api.SetBlindPosition("knx-2/1/1", 0) && api.WaitForCommands(), "the blind closed from the facade");
    LastWriteIs(gw, Ga(2, 1, 3), Request(Ga(2, 1, 3), {0x80, 0xFF}), "closed is 100 % down");
    Check(api.SetThermostatMode("knx-3/1/1", "off") && api.WaitForCommands(), "heating off from the facade");
    LastWriteIs(gw, Ga(3, 1, 4), Request(Ga(3, 1, 4), {0x80, 0x04}), "off is building protection, 4");
    Check(WaitFor([&] { return api.GetBlindPosition("knx-2/1/1") == 0; }, 3000), "the facade reads the blind closed");
    api.Shutdown();
    gw.Stop();
}

int main() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    std::error_code ec;
    const auto folder = std::filesystem::temp_directory_path(ec) /
                        ("knx-gateway-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(folder, ec);

    DatapointTypeTests();
    TextTests();
    CsvTests();
    XmlTests();
    ProjectTests(folder);
    GatewayTests(folder);
    FacadeTests(folder);

    std::filesystem::remove_all(folder, ec);
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
#ifdef _WIN32
    WSACleanup();
#endif
    return failures ? 1 : 0;
}
