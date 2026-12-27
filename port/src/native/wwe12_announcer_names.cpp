// The ring announcer says a superstar's name with the player's own recording (2.1, wwe12_announcer_names).
//
// A media pack (type=media, the Mod Maker's MEDIA page) brings media\names\<NNN>.wav for a superstar of the game, or
// media\names\<mod folder>.wav for an added one (its number: Documents\wwe12\superstar_slots.txt). 16-bit PCM, already
// at the level of the game's calls (the Mod Maker sets it). No such file: nothing changes at all.
//
// After "A recorded name (voice=)" of Kaiko's SvR 2011 PC port (port/src/superstar_mods.cpp, port/src/music.cpp
// PlayClip; MIT, Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors): the same idea - an
// announcer's clip name of our own, played by the port - written for WWE '12's code, which is close to SvR 2011's.
//
// The game (read in the code, 2026-12-27):
//   - sub_82711268(announcer, &name, category, index): a clip's name, "RA_JR_SSN_JOHNCENA_0", from the table of
//     sound.pac (135 categories of 64-byte names). By superstar number: 10 / 11 / 51 / 52 / 53 his name (entrance,
//     tag, winner), 4 / 6 / 7 "with <name>", 18 his whole recorded introduction (town, weight, name), 19-31 the same as a
//     champion (one per title; none: the title's clip then category 10). 57-130, index 0: Ricardo Rodriguez's own for
//     Alberto Del Rio (322). Index 400 and up: tag teams (left alone).
//   - sub_82711740(announcer, name): does the sound engine know this clip? (else the parts are said one by one)
//   - the clips go in a queue (sub_8272DB78), "RA_JR" made "RA_TC" by the announcer (sub_8271F790); sub_8272EF50 asks the
//     sound engine to prepare them (sub_82DF2350, its answer adds 1 to the counter given), and the queue starts once all
//     have answered. sub_8272F0C8 lets them go (sub_82DF2378).
//   - the queue plays them on two sound objects in turn (sub_8272E490), each a class with: +4 open (sub_8274CCF8, the name
//     at +32), +8 play (sub_8274C648), +16 stop (sub_8274C760), +60 state (sub_8274C2D0: 4 ready, 8 playing, 32 done),
//     +72 length and +76 position in ms (the next clip starts a little before the end), +88 pause, +92 resume.
// So our clip is named "RA_JR_MOD_<number>"; the sound engine never sees it, and the sound object that holds it answers
// for it from here while the port plays the recording.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xaudio2.h>
#endif

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/runtime.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_announcer_names, false, "WWE12",
                    "The ring announcer says a superstar's name with the recording of a media mod (Mod Maker, MEDIA "
                    "page). Without such a mod nothing changes.");

REXCVAR_DECLARE(bool, wwe12_superstar_mods);  // (off: PLAY WITHOUT MODS)

REX_EXTERN(__imp__sub_82711268);
REX_EXTERN(__imp__sub_82711740);
REX_EXTERN(__imp__sub_8272DA88);
REX_EXTERN(__imp__sub_8274CC88);
REX_EXTERN(__imp__sub_8274CCF8);
REX_EXTERN(__imp__sub_8274C648);
REX_EXTERN(__imp__sub_8274C760);
REX_EXTERN(__imp__sub_8274C2D0);
REX_EXTERN(__imp__sub_8274C250);
REX_EXTERN(__imp__sub_8274C280);
REX_EXTERN(__imp__sub_8274CB10);
REX_EXTERN(__imp__sub_8274C540);

namespace {
namespace fs = std::filesystem;

constexpr const char *kMark = "_MOD_";
constexpr u32 kDelRio = 322;

struct Clip {
  fs::path file;
  std::vector<u8> pcm;  // 16-bit samples, read when first said
  u32 channels = 0, rate = 0;
  bool read = false;
  u32 name = 0;  // "RA_JR_MOD_<number>" in guest memory
};

std::string ReadText(const fs::path &p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// The recordings of the installed media packs, by superstar number (read once, at the first call: the added
// superstars have their numbers by then).
std::map<u32, Clip> &Clips() {
  static std::map<u32, Clip> clips;
  static std::once_flag once;
  std::call_once(once, [] {
    if (!REXCVAR_GET(wwe12_announcer_names) || !REXCVAR_GET(wwe12_superstar_mods))
      return;
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (fs::directory_iterator it(rex::filesystem::GetExecutableFolder() / "mods" / ".svrmods" / "Media", ec), end;
         !ec && it != end; it.increment(ec))
      dirs.push_back(it->path());
    std::sort(dirs.begin(), dirs.end());
    std::map<std::string, u32> slots;
    if (auto *state = REX_KERNEL_STATE(); state && state->emulator()) {
      const std::string text = ReadText(state->emulator()->user_data_root() / "superstar_slots.txt");
      for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        if (const size_t eq = line.rfind('='); eq != std::string::npos)
          slots[line.substr(0, eq)] = u32(std::atoi(line.c_str() + eq + 1));
        at = end + 1;
      }
    }
    for (const auto &d : dirs) {
      if (fs::exists(d / "disabled", ec) || !fs::exists(d / "manifest.txt", ec))
        continue;
      for (fs::directory_iterator it(d / "media" / "names", ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".wav")
          continue;
        const std::string who = rex::path_to_utf8(it->path().stem());
        u32 number = 0;
        if (who.find_first_not_of("0123456789") == std::string::npos)
          number = u32(std::atoi(who.c_str()));
        else if (const auto s = slots.find(who); s != slots.end())
          number = s->second;
        if (number < 50 || number >= 1000) {
          BD_INFO("[announcer] {}: {} is not here, its name is left out", rex::path_to_utf8(d.filename()), who);
          continue;
        }
        clips[number].file = it->path();  // (two packs for one superstar: the last one)
        BD_INFO("[announcer] superstar {}: his name from {}", number, rex::path_to_utf8(d.filename()));
      }
      ec.clear();
    }
  });
  return clips;
}

std::mutex g_mutex;  // everything below, and the clips' samples

// The recording's samples (RIFF WAVE, 16-bit PCM, 1 or 2 channels); false if it can't be read. (g_mutex held)
bool Load(Clip &c) {
  if (c.read)
    return !c.pcm.empty();
  c.read = true;
  const std::string b = ReadText(c.file);
  const auto le = [&](size_t o, int n) {
    u32 v = 0;
    for (int i = 0; i < n; ++i)
      v |= u32(u8(b[o + size_t(i)])) << (8 * i);
    return v;
  };
  if (b.size() < 12 || b.compare(0, 4, "RIFF") || b.compare(8, 4, "WAVE"))
    return false;
  u32 format = 0, bits = 0;
  for (size_t q = 12; q + 8 <= b.size();) {
    const size_t len = le(q + 4, 4);
    if (!b.compare(q, 4, "fmt ") && len >= 16 && q + 24 <= b.size())
      format = le(q + 8, 2), c.channels = le(q + 10, 2), c.rate = le(q + 12, 4), bits = le(q + 22, 2);
    if (!b.compare(q, 4, "data")) {
      if (format != 1 || bits != 16 || c.channels < 1 || c.channels > 2 || c.rate < 8000 || c.rate > 96000)
        return false;
      const size_t size = std::min(len, b.size() - q - 8) / (2 * c.channels) * (2 * c.channels);
      c.pcm.assign(b.begin() + std::ptrdiff_t(q + 8), b.begin() + std::ptrdiff_t(q + 8 + size));
      return !c.pcm.empty();
    }
    q += 8 + len + (len & 1);
  }
  return false;
}

using Clock = std::chrono::steady_clock;

// The sound objects that hold a recording, and where each is (two at once for two names in a row: the queue opens the
// next one before the end of the first). The state is kept by the clock, so the announcer always goes on, even without
// a sound card.
enum class State { kReady, kPlaying, kDone };
struct Held {
  std::atomic<u32> cue{0};  // the sound object, 0: free
  State state = State::kReady;
  u32 number = 0;
  double length = 0;  // ms
  double before = 0;  // ms played before the last pause
  bool paused = false;
  Clock::time_point since;
#ifdef _WIN32
  IXAudio2SourceVoice *voice = nullptr;
#endif

  double Position() const {
    double at = before;
    if (state == State::kPlaying && !paused)
      at += std::chrono::duration<double, std::milli>(Clock::now() - since).count();
    return std::min(at, length);
  }
};
Held g_held[4];

Held *Of(u32 cue) {
  if (cue)
    for (Held &h : g_held)
      if (h.cue.load(std::memory_order_acquire) == cue)
        return &h;
  return nullptr;
}

#ifdef _WIN32
IXAudio2 *g_xa = nullptr;

void StopVoice(Held &h) {
  if (h.voice) {
    h.voice->Stop();
    h.voice->DestroyVoice();
    h.voice = nullptr;
  }
}

void StartVoice(Held &h, const Clip &c, float volume) {
  StopVoice(h);
  if (!g_xa) {
    static bool tried = false;
    if (tried)
      return;
    tried = true;
    // (asked for by name: an old Windows without it still starts the game)
    const HMODULE dll = LoadLibraryExW(L"XAudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using Create = HRESULT(WINAPI *)(IXAudio2 **, UINT32, XAUDIO2_PROCESSOR);
    const auto create = dll ? reinterpret_cast<Create>(GetProcAddress(dll, "XAudio2Create")) : nullptr;
    IXAudio2MasteringVoice *master = nullptr;
    if (!create || FAILED(create(&g_xa, 0, XAUDIO2_DEFAULT_PROCESSOR)) || FAILED(g_xa->CreateMasteringVoice(&master))) {
      if (g_xa)
        g_xa->Release();
      g_xa = nullptr;
      BD_INFO("[announcer] no XAudio2: the recording stays silent");
      return;
    }
  }
  WAVEFORMATEX f = {};
  f.wFormatTag = WAVE_FORMAT_PCM;
  f.nChannels = WORD(c.channels);
  f.nSamplesPerSec = c.rate;
  f.wBitsPerSample = 16;
  f.nBlockAlign = WORD(2 * c.channels);
  f.nAvgBytesPerSec = f.nSamplesPerSec * f.nBlockAlign;
  if (FAILED(g_xa->CreateSourceVoice(&h.voice, &f))) {
    h.voice = nullptr;
    return;
  }
  XAUDIO2_BUFFER b = {};
  b.Flags = XAUDIO2_END_OF_STREAM;
  b.AudioBytes = UINT32(c.pcm.size());
  b.pAudioData = c.pcm.data();
  h.voice->SetVolume(volume);
  if (FAILED(h.voice->SubmitSourceBuffer(&b)) || FAILED(h.voice->Start()))
    StopVoice(h);
}

void PauseVoice(Held &h, bool pause) {
  if (h.voice)
    pause ? (void)h.voice->Stop() : (void)h.voice->Start();
}
#else
void StopVoice(Held &) {}
void StartVoice(Held &, const Clip &, float) {}
void PauseVoice(Held &, bool) {}
#endif

// The number in "...RA_xx_MOD_<number>", 0 if it isn't one of ours.
u32 NumberIn(u32 text) {
  if (!text)
    return 0;
  char s[129];
  size_t n = 0;
  for (; n < 128; ++n)
    if (!(s[n] = char(bd::mem::try_load<u8>(text + u32(n)))))
      break;
  s[n] = 0;
  const char *m = std::strstr(s, kMark);
  return m ? u32(std::atoi(m + std::strlen(kMark))) : 0;
}

// The volume the game's own sound options give the announcer (category 11, as sub_82710BD8 sets on his sounds).
float Volume(PPCContext &ctx, u8 *base) {
  const u32 holder = bd::mem::try_load<u32>(0x83231754u);
  const u32 categories = holder ? bd::mem::try_load<u32>(holder + 44) : 0;
  if (!categories)
    return 1.0f;
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 512) & ~15u;
  c.r3.u64 = categories;
  c.r4.u64 = 11;
  __imp__sub_8272DA88(c, base);
  float volume = 1.0f;
  u32 node = c.r3.u32;
  for (int i = 0; node && i < 16; ++i) {
    const u32 bits = bd::mem::try_load<u32>(node + 32);
    float v;
    std::memcpy(&v, &bits, 4);
    volume *= v;
    node = bd::mem::try_load<u32>(node + 44);
  }
  return volume >= 0.0f && volume <= 1.0f ? volume : 1.0f;
}

void Forget(Held &h) {  // (g_mutex held)
  StopVoice(h);
  h.cue.store(0, std::memory_order_release);
}

}  // namespace

// The sound engine asked to prepare or let go one clip (r4: its name's address, r5: how many; r7: a counter its answer
// raises by one, sub_8272E040). True for one of ours: answered here (called by wwe12_sound_probe.cpp's hooks).
bool Wwe12AnnouncerPrepare(PPCContext &ctx, bool prepare) {
  if (ctx.r5.u32 != 1 || !ctx.r4.u32 || Clips().empty() || !NumberIn(bd::mem::try_load<u32>(ctx.r4.u32)))
    return false;
  if (const u32 counter = ctx.r7.u32; prepare && counter)
    bd::mem::store<u32>(counter, bd::mem::try_load<u32>(counter) + 1);
  ctx.r3.u64 = 0;
  return true;
}

// A clip's name by category and index.
extern "C" REX_FUNC(sub_82711268) {
  const u32 out = ctx.r4.u32, category = ctx.r5.u32, index = ctx.r6.u32;
  __imp__sub_82711268(ctx, base);
#ifdef _WIN32
  if (!out || Clips().empty())
    return;
  const bool name = category == 10 || category == 11 || (category >= 51 && category <= 53) || category == 4 ||
                    category == 6 || category == 7 || category == 18;
  const bool champion = category >= 19 && category <= 31, ricardo = category >= 57 && category <= 130;
  if (!name && !champion && !ricardo)
    return;
  const auto it = Clips().find(ricardo ? (index == 0 ? kDelRio : 0) : index);
  if (it == Clips().end())
    return;
  std::lock_guard<std::mutex> lock(g_mutex);
  Clip &c = it->second;
  if (!Load(c)) {
    static std::atomic<bool> told{false};
    if (!told.exchange(true))
      BD_INFO("[announcer] {} can't be read: the game's own name", rex::path_to_utf8(c.file));
    return;
  }
  if (champion) {  // (no such introduction: the title's clip, then the name)
    bd::mem::store<u32>(out, 0);
    ctx.r3.u64 = 0;
    return;
  }
  if (!c.name) {
    const std::string text = "RA_JR" + std::string(kMark) + std::to_string(it->first);
    c.name = REX_KERNEL_MEMORY()->SystemHeapAlloc(32, 4);
    if (!c.name)
      return;
    for (size_t i = 0; i <= text.size(); ++i)
      bd::mem::store<u8>(c.name + u32(i), u8(text.c_str()[i]));
  }
  BD_INFO("[announcer] superstar {}: his recording (category {})", it->first, category);
  bd::mem::store<u32>(out, c.name);
  ctx.r3.u64 = 1;
#endif
}

// Does the sound engine know the clip? Ours: yes.
extern "C" REX_FUNC(sub_82711740) {
  if (!Clips().empty() && NumberIn(ctx.r4.u32)) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_82711740(ctx, base);
}

// A sound object opened with a name (+32).
extern "C" REX_FUNC(sub_8274CCF8) {
  const u32 cue = ctx.r3.u32;
  if (!Clips().empty()) {
    const u32 number = NumberIn(cue + 32);
    std::lock_guard<std::mutex> lock(g_mutex);
    if (Held *h = Of(cue))
      Forget(*h);
    if (number) {
      const auto it = Clips().find(number);
      if (it != Clips().end() && Load(it->second)) {
        Held *h = &g_held[0];
        for (Held &x : g_held)
          if (!x.cue.load(std::memory_order_relaxed)) {
            h = &x;
            break;
          }
        Forget(*h);
        h->number = number;
        h->state = State::kReady;
        h->length = double(it->second.pcm.size()) / (2.0 * it->second.channels) / it->second.rate * 1000.0;
        h->before = 0;
        h->paused = false;
        h->cue.store(cue, std::memory_order_release);
      }
      ctx.r3.u64 = 0;
      return;
    }
  }
  __imp__sub_8274CCF8(ctx, base);
}

extern "C" REX_FUNC(sub_8274C648) {  // play
  if (Held *h = Of(ctx.r3.u32)) {
    const float volume = Volume(ctx, base);
    std::lock_guard<std::mutex> lock(g_mutex);
    if (h->state == State::kReady) {
      h->state = State::kPlaying;
      h->since = Clock::now();
      StartVoice(*h, Clips()[h->number], volume);
      BD_INFO("[announcer] superstar {}: said, {:.1f} s, volume {:.2f}", h->number, h->length / 1000.0, volume);
    }
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8274C648(ctx, base);
}

extern "C" REX_FUNC(sub_8274C2D0) {  // state
  if (Held *h = ctx.r4.u32 ? Of(ctx.r3.u32) : nullptr) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (h->state == State::kPlaying && h->Position() >= h->length)
      h->state = State::kDone;
    bd::mem::store<u32>(ctx.r4.u32, h->state == State::kReady ? 4u : h->state == State::kPlaying ? 8u : 32u);
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8274C2D0(ctx, base);
}

extern "C" REX_FUNC(sub_8274C250) {  // length, ms
  if (Held *h = ctx.r4.u32 ? Of(ctx.r3.u32) : nullptr) {
    std::lock_guard<std::mutex> lock(g_mutex);
    bd::mem::store<u32>(ctx.r4.u32, u32(h->length));
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8274C250(ctx, base);
}

extern "C" REX_FUNC(sub_8274C280) {  // position, ms
  if (Held *h = ctx.r4.u32 ? Of(ctx.r3.u32) : nullptr) {
    std::lock_guard<std::mutex> lock(g_mutex);
    bd::mem::store<u32>(ctx.r4.u32, u32(h->Position()));
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8274C280(ctx, base);
}

extern "C" REX_FUNC(sub_8274C760) {  // stop (an entrance skipped...); the game's code lets its own sound go
  if (Held *h = Of(ctx.r3.u32)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    Forget(*h);
  }
  __imp__sub_8274C760(ctx, base);
}

extern "C" REX_FUNC(sub_8274CC88) {  // the sound object is deleted
  if (Held *h = Of(ctx.r3.u32)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    Forget(*h);
  }
  __imp__sub_8274CC88(ctx, base);
}

extern "C" REX_FUNC(sub_8274CB10) {  // pause
  if (Held *h = Of(ctx.r3.u32)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!h->paused) {
      h->before = h->Position();
      h->paused = true;
      PauseVoice(*h, true);
    }
  }
  __imp__sub_8274CB10(ctx, base);
}

extern "C" REX_FUNC(sub_8274C540) {  // resume
  if (Held *h = Of(ctx.r3.u32)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (h->paused) {
      h->paused = false;
      h->since = Clock::now();
      if (h->state == State::kPlaying)
        PauseVoice(*h, false);
    }
  }
  __imp__sub_8274C540(ctx, base);
}
