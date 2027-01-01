// Small things to remember while the power is off. The device and the simulator
// each bring their own.
#pragma once
#include <map>
#include <string>

class Storage {
 public:
  virtual ~Storage() = default;
  virtual std::string read(const std::string& name) = 0;  // empty if there is nothing
  virtual void write(const std::string& name, const std::string& value) = 0;
};

class MemoryStorage : public Storage {  // forgets, for tests and samples
 public:
  std::string read(const std::string& name) override { return kept[name]; }
  void write(const std::string& name, const std::string& value) override { kept[name] = value, writes++; }
  std::map<std::string, std::string> kept;
  int writes = 0;
};
