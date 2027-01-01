#include "codes.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace {
struct Pair {
  char icao[5];
  const char* text;
};

// Checked against the vradarserver standing data (31 December 2026).
constexpr Pair kAirlines[] = {
    {"AAL", "AA"}, {"AAR", "OZ"}, {"AAY", "G4"}, {"ABX", "GB"}, {"ACA", "AC"}, {"AFR", "AF"}, {"AIC", "AI"}, {"AIQ", "FD"}, {"AMX", "AM"},
    {"ANA", "NH"}, {"ANZ", "NZ"}, {"ARG", "AR"}, {"ASA", "AS"}, {"AUA", "OS"}, {"AVA", "AV"}, {"AXB", "IX"}, {"AXM", "AK"}, {"AZU", "AD"},
    {"BAW", "BA"}, {"BEL", "SN"}, {"BOX", "3S"}, {"CAL", "CI"}, {"CCA", "CA"}, {"CES", "MU"}, {"CFG", "DE"}, {"CJT", "W8"}, {"CKS", "K4"},
    {"CLX", "CV"}, {"CMP", "CM"}, {"CPA", "CX"}, {"CSN", "CZ"}, {"CTN", "OU"}, {"DAL", "DL"}, {"DLH", "LH"}, {"EIN", "EI"}, {"EJU", "EC"},
    {"ELY", "LY"}, {"ETD", "EY"}, {"ETH", "ET"}, {"EVA", "BR"}, {"EWG", "EW"}, {"EXS", "LS"}, {"EZY", "U2"}, {"FDX", "FX"}, {"FFT", "F9"},
    {"FIN", "AY"}, {"GFA", "GF"}, {"GIA", "GA"}, {"GLO", "G3"}, {"GTI", "5Y"}, {"HAL", "HA"}, {"HVN", "VN"}, {"IBE", "IB"}, {"IBS", "I2"},
    {"ICE", "FI"}, {"IGO", "6E"}, {"ITY", "AZ"}, {"JAF", "TB"}, {"JAL", "JL"}, {"JBU", "B6"}, {"JST", "JQ"}, {"JZA", "QK"}, {"KAL", "KE"},
    {"KLM", "KL"}, {"KQA", "KQ"}, {"LAN", "LA"}, {"LNI", "JT"}, {"LOT", "LO"}, {"MAS", "MH"}, {"MEA", "ME"}, {"MSR", "MS"}, {"MXY", "MX"},
    {"NOS", "NO"}, {"NOZ", "DY"}, {"PAL", "PR"}, {"PGT", "PC"}, {"PIA", "PK"}, {"POE", "PD"}, {"QFA", "QF"}, {"QTR", "QR"}, {"QXE", "QX"},
    {"RAM", "AT"}, {"RJA", "RJ"}, {"ROU", "RV"}, {"RYR", "FR"}, {"SAA", "SA"}, {"SAS", "SK"}, {"SCX", "SY"}, {"SIA", "SQ"}, {"SVA", "SV"},
    {"SWA", "WN"}, {"SWG", "WG"}, {"SWR", "LX"}, {"TAM", "JJ"}, {"TAP", "TP"}, {"THA", "TG"}, {"THY", "TK"}, {"TOM", "BY"}, {"TRA", "HV"},
    {"TSC", "TS"}, {"TVF", "TO"}, {"UAE", "EK"}, {"UAL", "UA"}, {"UPS", "5X"}, {"VIR", "VS"}, {"VIV", "VB"}, {"VLG", "VY"}, {"VOI", "Y4"},
    {"VOZ", "VA"}, {"WJA", "WS"}, {"WZZ", "W6"}};

// From the FAA's order JO 7340.2 up to H, and from OpenFlights after that, put
// right where an airline has changed its name since.
constexpr Pair kRadio[] = {
    {"AAL", "AMERICAN"}, {"AAR", "ASIANA"}, {"AAY", "ALLEGIANT"}, {"ABX", "ABEX"}, {"ACA", "AIR CANADA"}, {"AFR", "AIRFRANS"}, {"AHY", "AZAL"},
    {"AIC", "AIRINDIA"}, {"AIQ", "THAI ASIA"}, {"AJT", "AMERIJET"}, {"AMX", "AEROMEXICO"}, {"ANA", "ALL NIPPON"}, {"ANZ", "NEW ZEALAND"},
    {"ARG", "ARGENTINA"}, {"ASA", "ALASKA"}, {"ASH", "AIR SHUTTLE"}, {"AUA", "AUSTRIAN"}, {"AVA", "AVIANCA"}, {"AWI", "WISCONSIN"},
    {"BAW", "SPEEDBIRD"}, {"BCS", "EUROTRANS"}, {"BEL", "BEELINE"}, {"BTI", "AIRBALTIC"}, {"CAL", "DYNASTY"}, {"CCA", "AIR CHINA"},
    {"CES", "CHINA EASTERN"}, {"CFG", "CONDOR"}, {"CHH", "HAINAN"}, {"CJT", "CARGOJET"}, {"CKS", "CONNIE"}, {"CLX", "CARGOLUX"}, {"CMP", "COPA"},
    {"CPA", "CATHAY"}, {"CSN", "CHINA SOUTHERN"}, {"CTN", "CROATIA"}, {"DAL", "DELTA"}, {"DLH", "LUFTHANSA"}, {"EDV", "ENDEAVOR"},
    {"EIN", "SHAMROCK"}, {"EJA", "EXECJET"}, {"EJU", "ALPINE"}, {"ELY", "ELAL"}, {"ENY", "ENVOY"}, {"ETD", "ETIHAD"}, {"ETH", "ETHIOPIAN"},
    {"EVA", "EVA"}, {"EWG", "EUROWINGS"}, {"EXS", "CHANNEX"}, {"EZS", "TOPSWISS"}, {"EZY", "EASY"}, {"FDX", "FEDEX"}, {"FFT", "FRONTIER"},
    {"FIN", "FINNAIR"}, {"GEC", "LUFTHANSA CARGO"}, {"GFA", "GULF AIR"}, {"GIA", "INDONESIA"}, {"GJS", "LINDBERGH"}, {"GTI", "GIANT"},
    {"HAL", "HAWAIIAN"}, {"IBE", "IBERIA"}, {"ICE", "ICEAIR"}, {"IGO", "IFLY"}, {"ITY", "ITARROW"}, {"JAF", "BEAUTY"}, {"JAL", "JAPANAIR"},
    {"JBU", "JETBLUE"}, {"JIA", "BLUE STREAK"}, {"JST", "JETSTAR"}, {"JSX", "BIGSTRIPE"}, {"JZA", "JAZZ"}, {"KAL", "KOREANAIR"}, {"KAP", "CAIR"},
    {"KLM", "KLM"}, {"KQA", "KENYA"}, {"KZR", "ASTANALINE"}, {"LNI", "LION INTER"}, {"LOT", "POLLOT"}, {"LXJ", "FLEXJET"}, {"MAS", "MALAYSIAN"},
    {"MEA", "CEDAR JET"}, {"MPH", "MARTINAIR"}, {"MSR", "EGYPTAIR"}, {"MXY", "MOXY"}, {"NCA", "NIPPON CARGO"}, {"NKS", "SPIRIT WINGS"},
    {"NOS", "MOONFLOWER"}, {"PAL", "PHILIPPINE"}, {"PDT", "PIEDMONT"}, {"PGT", "SUNTURK"}, {"PIA", "PAKISTAN"}, {"QFA", "QANTAS"}, {"QTR", "QATARI"},
    {"QXE", "HORIZON AIR"}, {"RAM", "ROYALAIR MAROC"}, {"RJA", "JORDANIAN"}, {"ROU", "ROUGE"}, {"RPA", "BRICKYARD"}, {"RYR", "RYANAIR"},
    {"SAA", "SPRINGBOK"}, {"SAS", "SCANDINAVIAN"}, {"SCX", "SUN COUNTRY"}, {"SIA", "SINGAPORE"}, {"SKW", "SKYWEST"}, {"SVA", "SAUDIA"},
    {"SWA", "SOUTHWEST"}, {"SWG", "SUNWING"}, {"SWR", "SWISS"}, {"TAM", "TAM"}, {"TAP", "AIR PORTUGAL"}, {"THA", "THAI"}, {"THY", "TURKISH"},
    {"TRA", "TRANSAVIA"}, {"TSC", "TRANSAT"}, {"TVF", "FRENCH SUN"}, {"UAE", "EMIRATES"}, {"UAL", "UNITED"}, {"UCA", "COMMUTAIR"}, {"UPS", "UPS"},
    {"VIR", "VIRGIN"}, {"VIV", "AEROENLACES"}, {"VLG", "VUELING"}, {"VOI", "VOLARIS"}, {"VOZ", "VELOCITY"}, {"WEN", "ENCORE"}, {"WJA", "WESTJET"},
    {"WZZ", "WIZZAIR"}};

constexpr Pair kAircraft[] = {
    {"A19N", "A319NEO"}, {"A20N", "A320NEO"}, {"A21N", "A321NEO"}, {"A306", "A300"}, {"A332", "A330-200"}, {"A333", "A330-300"},
    {"A338", "A330-800"}, {"A339", "A330-900"}, {"A343", "A340-300"}, {"A346", "A340-600"}, {"A359", "A350-900"}, {"A35K", "A350-1000"},
    {"A388", "A380"}, {"AT45", "ATR 42"}, {"AT46", "ATR 42"}, {"AT75", "ATR 72"}, {"AT76", "ATR 72"}, {"B37M", "737 MAX 7"},
    {"B38M", "737 MAX 8"}, {"B39M", "737 MAX 9"}, {"B3XM", "737 MAX10"}, {"B712", "717"}, {"B733", "737-300"}, {"B734", "737-400"},
    {"B735", "737-500"}, {"B737", "737-700"}, {"B738", "737-800"}, {"B739", "737-900"}, {"B744", "747-400"}, {"B748", "747-8"},
    {"B752", "757-200"}, {"B753", "757-300"}, {"B762", "767-200"}, {"B763", "767-300"}, {"B764", "767-400"}, {"B772", "777-200"},
    {"B77L", "777-200LR"}, {"B773", "777-300"}, {"B77W", "777-300ER"}, {"B778", "777-8"}, {"B779", "777-9"}, {"B788", "787-8"},
    {"B789", "787-9"}, {"B78X", "787-10"}, {"BCS1", "A220-100"}, {"BCS3", "A220-300"}, {"C172", "CESSNA172"}, {"C182", "CESSNA182"},
    {"CRJ2", "CRJ-200"}, {"CRJ7", "CRJ-700"}, {"CRJ9", "CRJ-900"}, {"CRJX", "CRJ-1000"}, {"DH8D", "DASH 8"}, {"E135", "ERJ-135"},
    {"E145", "ERJ-145"}, {"E170", "E170"}, {"E190", "E190"}, {"E195", "E195"}, {"E290", "E190-E2"}, {"E295", "E195-E2"},
    {"E75L", "E175"}, {"E75S", "E175"}, {"MD11", "MD-11"}, {"PC12", "PILATUS12"}};

// Everything else is drawn as a standard narrow-body.
struct ShapeCodes {
  AircraftShape shape;
  const char* codes;
};
constexpr ShapeCodes kShapes[] = {
    {AircraftShape::NarrowLong, "A321 A21N B739 B39M B3XM B752 B753"},
    {AircraftShape::NarrowShort, "E170 E75L E75S E190 E195 E290 E295"},
    {AircraftShape::Wide, "A306 A30B A310 A332 A333 A337 A338 A339 A342 A343 A345 A346 A359 A35K B762 B763 B764 B772 B77L B773 B77W B778 B779 "
                          "B788 B789 B78X DC10 MD11"},
    {AircraftShape::Turboprop, "AT43 AT45 AT46 AT72 AT73 AT75 AT76 DH8A DH8B DH8C DH8D SF34 SB20 F50 E120 D328 JS41"},
    {AircraftShape::RearJet, "CRJ1 CRJ2 CRJ7 CRJ9 CRJX E135 E145 E45X B712 MD81 MD82 MD83 MD87 MD88 MD90 F70 F100"},
    {AircraftShape::Jumbo747, "B741 B742 B743 B744 B748 B74S BLCF"},
    {AircraftShape::A380, "A388"}};

// Types that can weigh 300,000 pounds or more at takeoff.
constexpr const char* kHeavy = " A306 A30B A310 A332 A333 A337 A338 A339 A342 A343 A345 A346 A359 A35K A388 A124 A225 B701 B703 B741 B742 B743 B744 B748 B74S BLCF B762 B763 B764 "
                               "B772 B77L B773 B77W B778 B779 B788 B789 B78X C17 C5M DC10 DC87 IL76 IL96 K35R KC46 MD11 ";

template <size_t N>
const char* textFor(const Pair (&rows)[N], const std::string& code) {
  for (const auto& r : rows) if (code == r.icao) return r.text;
  return nullptr;
}
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return c >= 'A' && c <= 'Z'; }
bool isCallsign(const std::string& s) { return s.size() > 3 && isLetter(s[0]) && isLetter(s[1]) && isLetter(s[2]); }
}  // namespace

std::string flightNumberOf(const std::string& c) {
  if (!isCallsign(c) || !std::all_of(c.begin() + 3, c.end(), isDigit)) return c;
  const char* iata = textFor(kAirlines, c.substr(0, 3));
  const size_t first = std::min(c.find_first_not_of('0', 3), c.size() - 1);  // AMX025 is AM25
  return iata ? iata + c.substr(first) : c;
}

std::string callsignOf(const std::string& n) {
  if (isCallsign(n)) return n;
  for (const auto& a : kAirlines) if (n.size() > 2 && n.compare(0, 2, a.text) == 0) return a.icao + n.substr(2);
  return "";
}

std::string airlineOf(const std::string& n) {
  if (!isCallsign(n)) return n.size() > 2 && std::all_of(n.begin() + 2, n.end(), isDigit) ? n.substr(0, 2) : "";
  const char* iata = textFor(kAirlines, n.substr(0, 3));
  return iata ? iata : "";
}

std::string radioName(const std::string& c) {
  if (!isCallsign(c)) return "";
  const char* name = textFor(kRadio, c.substr(0, 3));
  return name ? name + (" " + c.substr(std::min(c.find_first_not_of('0', 3), c.size() - 1))) : "";
}

bool isHeavy(const std::string& type) { return !type.empty() && std::string(kHeavy).find(" " + type + " ") != std::string::npos; }

std::string aircraftName(const std::string& code) {
  const char* name = textFor(kAircraft, code);
  return name ? name : code;
}

AircraftShape aircraftShape(const std::string& code) {
  if (code.empty()) return AircraftShape::Narrow;
  for (const auto& s : kShapes)
    if ((std::string(" ") + s.codes + " ").find(" " + code + " ") != std::string::npos) return s.shape;
  return AircraftShape::Narrow;
}
