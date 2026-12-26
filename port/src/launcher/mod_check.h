// The traffic light on PLAY: the Mod Maker's mod doctor (CHECK MODS) run without a window, in the background.
//
// The doctor lives in the Mod Maker (modmaker/mod_doctor.h: it reads the mods' files with svrfmt and the game's disc);
// the launcher does not link that code. It starts "WWE12 Mod Maker.exe --check-mods <file> [--lang fr]" (no window), which
// writes the problems and ends; this class reads the file. Informative only: nothing here ever blocks PLAY.
//
// Result file: "mods<TAB>n", then "level<TAB>mod<TAB>text" per problem (level 2: it will go wrong, 1: maybe, 0: good to
// know), then "end". A file without "end" is a check that did not finish (shown as unavailable).
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace modcheck {

namespace fs = std::filesystem;

struct Item {
  int level = 1;
  std::string mod, text;
};

struct Snapshot {
  enum State { Unavailable, Running, Done } state = Unavailable;
  int mods = 0;
  std::vector<Item> items;
  int Count(int level) const {
    int n = 0;
    for (const Item &i : items)
      n += i.level == level;
    return n;
  }
};

class Runner {
 public:
  ~Runner() {
    if (thread_.joinable())
      thread_.join();
  }

  bool Available(const fs::path &exe_dir) const {
    std::error_code ec;
    return fs::exists(exe_dir / L"WWE12 Mod Maker.exe", ec);
  }

  // Starts a check (ignored while one runs). The result is read with Get().
  void Start(const fs::path &exe_dir, bool french) {
    if (running_.exchange(true))
      return;
    if (thread_.joinable())
      thread_.join();
    {
      std::lock_guard<std::mutex> l(mutex_);
      snap_.state = Snapshot::Running;
    }
    thread_ = std::thread([this, exe_dir, french] { Work(exe_dir, french); });
  }

  bool Running() const { return running_.load(); }

  Snapshot Get() {
    std::lock_guard<std::mutex> l(mutex_);
    return snap_;
  }

  // The report's mod part as text.
  static std::string AsText(const Snapshot &s) {
    std::string out;
    if (s.state != Snapshot::Done)
      return "Mod check: not available\n";
    out += "Mod check: " + std::to_string(s.mods) + " mod(s) read, " + std::to_string(s.Count(2)) + " problem(s), " +
           std::to_string(s.Count(1)) + " warning(s), " + std::to_string(s.Count(0)) + " note(s)\n";
    for (const Item &i : s.items)
      out += std::string(i.level == 2 ? "  [PROBLEM] " : i.level == 1 ? "  [warning] " : "  [note] ") + i.mod + ": " + i.text + "\n";
    return out;
  }

 private:
  std::atomic<bool> running_{false};
  std::thread thread_;
  std::mutex mutex_;
  Snapshot snap_;

  void Work(const fs::path &exe_dir, bool french) {
    Snapshot out;
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const fs::path result = fs::path(tmp) / (L"wwe12_modcheck_" + std::to_wstring(GetCurrentProcessId()) + L".txt");
    std::error_code ec;
    fs::remove(result, ec);
    const fs::path exe = exe_dir / L"WWE12 Mod Maker.exe";
    std::wstring cmd = L"\"" + exe.wstring() + L"\" --check-mods \"" + result.wstring() + L"\" --lang " +
                       (french ? L"fr" : L"en");
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (fs::exists(exe, ec) &&
        CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, exe_dir.wstring().c_str(),
                       &si, &pi)) {
      const DWORD wait = WaitForSingleObject(pi.hProcess, 120000);
      if (wait != WAIT_OBJECT_0)
        TerminateProcess(pi.hProcess, 1);
      CloseHandle(pi.hThread);
      CloseHandle(pi.hProcess);
      std::ifstream in(result, std::ios::binary);
      std::string line;
      bool end = false;
      while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
          line.pop_back();
        if (line == "end") {
          end = true;
          break;
        }
        if (line.rfind("mods\t", 0) == 0) {
          out.mods = atoi(line.c_str() + 5);
          continue;
        }
        const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos)
          continue;
        Item it;
        it.level = std::clamp(atoi(line.substr(0, a).c_str()), 0, 2);
        it.mod = line.substr(a + 1, b - a - 1);
        it.text = line.substr(b + 1);
        out.items.push_back(std::move(it));
      }
      out.state = end ? Snapshot::Done : Snapshot::Unavailable;
    }
    fs::remove(result, ec);
    {
      std::lock_guard<std::mutex> l(mutex_);
      snap_ = std::move(out);
    }
    running_ = false;
  }
};

}  // namespace modcheck
