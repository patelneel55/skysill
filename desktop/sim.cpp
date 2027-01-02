// Runs the real display code on this computer and serves it to a browser.
// Starts with live flights; the page can switch to made-up ones.
// With live flights, everything the device remembers is kept in build/saved.
// Usage: sim [port]. Run from the project folder. Only this computer can connect.
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstring>
#include <ctime>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>

#include "app.h"
#include "curl_client.h"
#include "form.h"
#include "json.h"
#include "live_source.h"
#include "sample_source.h"
#include "screens.h"
#include "text.h"

namespace {

constexpr Utc kFirst = fixtures::kLeahDeparture - 4 * 3600, kLast = fixtures::kLeahArrival + 20 * 3600;

class FileStorage : public Storage {
 public:
  std::string read(const std::string& name) override {
    std::ifstream f(path(name));
    return {std::istreambuf_iterator<char>(f), {}};
  }
  void write(const std::string& name, const std::string& value) override {
    mkdir("build", 0755);
    mkdir("build/saved", 0755);
    // Whole or not at all, should it be stopped halfway.
    const std::string next = path(name + ".new");
    if (std::ofstream f(next); !(f << value) || !f.flush()) return;
    std::rename(next.c_str(), path(name).c_str());
  }

 private:
  static std::string path(const std::string& name) { return "build/saved/" + name; }
};

// The sample day never changes, and a real orbit is only good for some days, so
// that day has an orbit of its own.
void fetchForSamples(HttpJob& job) {
  if (job.url != stationUrl()) return fetchWithCurl(job);
  job.status = 200;
  job.body = R"([{"EPOCH":"2026-12-26T12:00:00","MEAN_MOTION":15.495,"ECCENTRICITY":0.0005,"INCLINATION":51.63,"RA_OF_ASC_NODE":225,"ARG_OF_PERICENTER":200,"MEAN_ANOMALY":0,"BSTAR":0.0003}])";
}

enum class Start { Live, LiveFirstTime, Samples, SamplesFirstTime };

// The device plus the things only a simulator has: its own clock and events.
// With live flights the clock is the real one, and nothing can be made to happen.
class World {
 public:
  explicit World(Start start)
      : live_(start == Start::Live || start == Start::LiveFirstTime), app_(live_ ? static_cast<FlightSource&>(real_) : source_, &web_, start == Start::Live ? static_cast<Storage*>(&files_) : &memory_) {
    if (start == Start::LiveFirstTime || start == Start::SamplesFirstTime) {
      app_.startSetup("48291730");
      return;
    }
    if (app_.needsSetup()) app_.setHome({"Hoboken, New Jersey", 40.744, -74.032});
    if (live_) return;
    app_.setKey("sample");
    for (const auto& [person, number] : {std::pair{"LEAH", "UA2834"}, {"MAYA", "AS386"}, {"ARJUN", "BA117"}}) {
      const auto found = source_.lookup(number, "2026-12-26", now());
      app_.add(person, found.matches.at(0), "2026-12-26", found.matches[0].dest == "EWR", now());
    }
  }
  World(const World&) = delete;

  void step(double dt) {
    if (live_) clock_ = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    else clock_ = std::min(clock_ + dt * speed_, static_cast<double>(kLast));
    web_.deliver();
    frameAt_ = std::chrono::steady_clock::now();
    // Joining a network takes a moment, and the password "wrong" is wrong.
    joining_ = app_.setup() == Setup::Connecting ? joining_ + dt : 0;
    if (joining_ > 3) app_.wifiResult(app_.wifiPassword() != "wrong");
    app_.frame(now(), dt, canvas_);
  }

  bool command(const std::string& name, double value, int id) {
    if (name == "next") app_.display().next();
    else if (name == "turn") app_.controls().turn(static_cast<int>(value));
    else if (name == "knob") app_.controls().knob(value > 0, sinceFrame() - std::max(0.0, value - 1) / 1000);  // 1 and the milliseconds since
    else if (name == "button") app_.controls().button(value);
    else if (name == "knock") app_.controls().knock();
    else if (name == "shake") app_.controls().shake();
    else if (live_) return false;
    else if (name == "clock") clock_ = std::clamp(value, static_cast<double>(kFirst), static_cast<double>(kLast));
    else if (name == "speed") speed_ = std::clamp(value, 0.0, 600.0);
    else if (name == "offline") source_.offline = value;
    else if (name == "planes") source_.planes = value;
    else {
      TrackedFlight* f = nullptr;
      for (const auto& e : app_.entries()) if (e.flight.id == id) f = source_.story(e.key);
      if (!f) return false;
      if (name == "cancel") f->cancelled = value;
      else if (name == "divert") f->diverted = value, f->divertedTo = value ? "PHL" : "";
      else if (name == "delay") {
        const Utc by = static_cast<Utc>(value) * 60;
        if (clock_ < f->actDep) f->estDep += by, f->actDep += by;
        f->estArr += by, f->actArr += by;
      } else return false;
    }
    return true;
  }

  std::string json() {
    const Rotator& r = app_.display().rotator();
    JsonWriter j;
    j.object().field("mode", app_.modes().menuOpen() ? "MENU" : app_.modes().name()).field("showing", app_.modes().showsFlights()).field("sound", app_.wantsSound()).field("live", live_);
    j.field("clock", now()).field("first", kFirst).field("last", kLast).field("speed", speed_).field("offline", source_.offline).field("planes", source_.planes);
    j.field("index", r.current() ? static_cast<int>(r.index()) : -1).array("playlist");
    for (const Slide& s : r.list()) {
      std::string who;
      for (const auto& e : app_.entries()) if (e.flight.id == s.flightId) who = e.flight.person.empty() ? e.flight.flightNo : e.flight.person;
      j.object().field("screen", infoFor(s.screen).name).field("who", who).field("seconds", s.seconds).end();
    }
    j.end().array("flights");
    for (const auto& e : app_.entries())
      if (const TrackedFlight* f = source_.story(e.key))
        j.object().field("id", e.flight.id).field("person", e.flight.person).field("flight", f->flightNo).field("cancelled", f->cancelled).field("diverted", f->diverted).end();
    j.end().end();
    return j.text();
  }

  // Brightness is a panel setting on the device, so it is applied here.
  std::string pixels() const {
    std::string s(reinterpret_cast<const char*>(canvas_.data()), Canvas::kBytes);
    for (char& c : s) c = static_cast<char>(static_cast<uint8_t>(static_cast<uint8_t>(c) * app_.brightness()));
    return s;
  }

  // From the computer's microphone, if the page was allowed to use it.
  void hear(const std::string& bytes) {
    std::vector<int16_t> samples(bytes.size() / 2);
    std::memcpy(samples.data(), bytes.data(), samples.size() * 2);
    app_.hear(samples.data(), samples.size());
  }

  App& app() { return app_; }
  Utc now() const { return static_cast<Utc>(clock_); }

 private:
  double sinceFrame() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - frameAt_).count(); }

  const bool live_;
  SampleSource source_;
  HttpQueue web_{live_ ? fetchWithCurl : fetchForSamples};

  FileStorage files_;
  LiveSource real_{web_, &files_};
  MemoryStorage memory_;
  std::chrono::steady_clock::time_point frameAt_ = std::chrono::steady_clock::now();
  App app_;
  Canvas canvas_;
  double clock_ = static_cast<double>(fixtures::timeAt(.4)), speed_ = 60, joining_ = 0;
};

std::string header(const std::string& head, const std::string& name) {
  std::istringstream in(head);
  std::string line;
  while (std::getline(in, line)) {
    const size_t colon = line.find(':');
    if (colon != name.size() || !std::equal(name.begin(), name.end(), line.begin(), [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); })) continue;
    line.erase(line.find_last_not_of(" \r") + 1);
    return trimmed(line.substr(colon + 1));
  }
  return "";
}

Response page(const char* file) {
  std::ifstream f(file, std::ios::binary);
  Response r{200, "text/html; charset=utf-8", {std::istreambuf_iterator<char>(f), {}}};
  if (r.body.empty()) r = {500, "text/plain", std::string(file) + " not found. Start the simulator from the project folder."};
  return r;
}

// Lets an open page notice that it is out of date.
std::string lastModified(const char* file) {
  struct stat s {};
  if (stat(file, &s)) return "";
  char text[64];
  std::strftime(text, sizeof text, "\r\nLast-Modified: %a, %d %b %Y %H:%M:%S GMT", std::gmtime(&s.st_mtime));
  return text;
}

std::string respond(std::unique_ptr<World>& world, const std::string& raw, size_t headEnd) {
  Request q;
  std::istringstream in(raw);
  std::string target;
  in >> q.method >> target;
  const size_t mark = target.find('?');
  q.path = target.substr(0, mark);
  if (mark != std::string::npos) readForm(target.substr(mark + 1), q.params);
  if (raw.substr(0, headEnd).find("application/x-www-form-urlencoded") != std::string::npos) readForm(raw.substr(headEnd), q.params);

  q.host = header(raw.substr(0, headEnd), "host");
  q.origin = header(raw.substr(0, headEnd), "origin");

  Response r{404, "application/json", "{}"};
  std::string extra;
  if (q.method == "GET" && q.path == "/") r = page("desktop/sim.html");
  else if (q.method == "GET" && q.path == "/device") r = page("data/index.html"), extra = lastModified("data/index.html");
  else if (q.method == "GET" && q.path == "/locate") r = page("web/locate.html");
  else if (q.method == "GET" && q.path == "/overpass.woff2") r = page("data/overpass.woff2"), r.type = "font/woff2";
  else if (q.method == "GET" && q.path == "/frame") r = {200, "application/octet-stream", world->pixels()};
  else if (q.method == "GET" && q.path == "/sim") r = {200, "application/json", world->json()};
  else if (q.method == "POST" && q.path == "/sim") {
    const std::string what = q.params["do"];
    bool ok = true;
    static const std::map<std::string, Start> starts = {
        {"live", Start::Live}, {"livefirsttime", Start::LiveFirstTime}, {"reset", Start::Samples}, {"firsttime", Start::SamplesFirstTime}};
    if (const auto s = starts.find(what); s != starts.end()) {
      world->app().save();
      world = std::make_unique<World>(s->second);
    }
    else ok = world->command(what, std::atof(q.params["value"].c_str()), std::atoi(q.params["id"].c_str()));
    world->step(0);
    if (ok) r = {200, "application/json", world->json()};
  } else if (q.method == "POST" && q.path == "/sound") {
    world->hear(raw.substr(headEnd));
    r = {200, "application/json", "{}"};
  } else if (q.method == "GET" && q.path == "/api/networks") {  // the device will scan for these
    r = {200, "application/json", R"([{"name":"Home","bars":3,"locked":true},{"name":"Home-Guest","bars":3,"locked":false},{"name":"Maple 2.4","bars":2,"locked":true},{"name":"NETGEAR41","bars":1,"locked":true}])"};
  } else if (q.path.compare(0, 5, "/api/") == 0) {
    r = world->app().handle(q, world->now());
  }
  return "HTTP/1.1 " + std::to_string(r.status) + (r.status == 200 ? " OK" : " Error") + "\r\nContent-Type: " + r.type + "\r\nContent-Length: " +
         std::to_string(r.body.size()) + extra + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + r.body;
}

struct Client {
  int fd;
  std::string in, out;
};

// Returns false when the connection is finished.
bool serve(std::unique_ptr<World>& world, Client& c) {
  if (c.out.empty()) {
    char buf[4096];
    const ssize_t n = read(c.fd, buf, sizeof buf);
    if (n <= 0) return n < 0 && errno == EAGAIN;
    c.in.append(buf, n);
    if (c.in.size() > 16384) return false;
    const size_t head = c.in.find("\r\n\r\n");
    if (head == std::string::npos) return true;
    size_t length = 0;
    std::string lower = c.in.substr(0, head);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) { return std::tolower(ch); });
    if (const size_t at = lower.find("content-length:"); at != std::string::npos) length = std::strtoul(lower.c_str() + at + 15, nullptr, 10);
    if (c.in.size() < head + 4 + length) return true;
    c.out = respond(world, c.in, head + 4);
  }
  const ssize_t n = write(c.fd, c.out.data(), c.out.size());
  if (n < 0) return errno == EAGAIN;
  c.out.erase(0, n);
  return !c.out.empty();
}
}  // namespace

int main(int argc, char** argv) {
  const int port = argc > 1 ? std::atoi(argv[1]) : 8032;
  std::signal(SIGPIPE, SIG_IGN);
  umask(077);  // what it saves can include a FlightAware key and an address
  const int listener = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) || listen(listener, 16)) {
    std::cerr << "Port " << port << " is in use. Try: make sim PORT=8033\n";
    return 1;
  }
  fcntl(listener, F_SETFL, O_NONBLOCK);
  std::cout << "Simulator running at http://localhost:" << port << "  (Ctrl-C to stop)" << std::endl;

  using Clock = std::chrono::steady_clock;
  constexpr auto kFrame = std::chrono::milliseconds(33);
  auto world = std::make_unique<World>(Start::Live);
  std::vector<Client> clients;
  auto last = Clock::now(), due = last;
  for (;;) {
    const auto now = Clock::now();
    if (now >= due) {
      world->step(std::min(.25, std::chrono::duration<double>(now - last).count()));
      last = now;
      due = now + kFrame;
    }
    std::vector<pollfd> fds = {{listener, POLLIN, 0}};
    for (const auto& c : clients) fds.push_back({c.fd, static_cast<short>(c.out.empty() ? POLLIN : POLLOUT), 0});
    const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(due - Clock::now()).count();
    if (poll(fds.data(), fds.size(), static_cast<int>(std::max<long long>(0, wait))) <= 0) continue;
    for (size_t i = clients.size(); i-- > 0;)
      if (fds[i + 1].revents && !serve(world, clients[i])) {
        close(clients[i].fd);
        clients.erase(clients.begin() + i);
      }
    if (fds[0].revents)
      for (int fd; (fd = accept(listener, nullptr, nullptr)) >= 0;) {
        fcntl(fd, F_SETFL, O_NONBLOCK);
        clients.push_back({fd, "", ""});
      }
  }
}
