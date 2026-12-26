// Community creations: the shared, read-only part (launcher DISCOVERY tab, Mod Maker CAW browser).
//
// What is here: the index.json of a community repository (format 1) read and CHECKED, SHA-256, the safe-path rules, the
// list of repositories (in the code, nothing typed by the player), the consent file, and a download that is capped in
// size and talks HTTPS to raw.githubusercontent.com only (WinHTTP, read-only: nothing is ever sent). No ImGui here: each
// program draws its own screens.
//
// Rules (docs/etude_discovery_launcher_2_0.md, docs/etude_creations_communaute_2_0.md §3):
//  - nothing is read from the network before the player has said yes (ConsentGiven);
//  - an entry is shown only if every field passes its check (an index is data from the outside); a bad entry is
//    skipped, never repaired;
//  - a mod made from the player's own disc (private=1 in its manifest: PS2, ports of other games) is never listed
//    and never shared: an entry marked private is skipped, and Manager::InstallDownloaded refuses a zip whose
//    manifest says private=1;
//  - the file's SHA-256 must be the index's (the index is required to give it) and its real size the declared one;
//  - paths are relative to the repository, plain characters only: no "..", no "\", no ":", no leading "/".
//
// Index format ("format": 1), the fields of Kaiko's server cards plus sha256 (ours is required):
//   { "format": 1, "name": "...", "entries": [ { "id", "name", "author", "version", "types": ["superstar", ...],
//     "tags": [...], "size", "sha256", "url", "downloads", "created", "updated", "description", "upvotes",
//     "pics": [ up to 4 image paths ], "preview": "thumbnail path", "preview_size", "original_creator",
//     "port_version", "notes", "private": false } ] }
// A single "type": "caw" is read as types = ["caw"].
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace community {

// ---- limits -------------------------------------------------------------------------------------------------
constexpr uint64_t kMaxIndexBytes = 4ull << 20;    // index.json
constexpr uint64_t kMaxModBytes = 50ull << 20;      // a .svrmod
constexpr uint64_t kMaxCawBytes = 4ull << 20;       // a .wwe12caw
constexpr uint64_t kMaxPreviewBytes = 64ull << 10;  // a thumbnail
constexpr uint64_t kMaxPicBytes = 2ull << 20;       // a big picture
constexpr size_t kMaxEntries = 2000;
constexpr size_t kMaxPics = 4;

// ---- JSON (small, strict, with a depth limit) -----------------------------------------------------------------

struct Value {
  enum Type { Null, Bool, Number, String, Array, Object } type = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<Value> items;        // Array
  std::vector<std::string> keys;   // Object (same order as `items`)

  const Value *Get(const char *key) const {
    if (type != Object)
      return nullptr;
    for (size_t i = 0; i < keys.size(); ++i)
      if (keys[i] == key)
        return &items[i];
    return nullptr;
  }
  std::string Str(const char *key, const std::string &def = {}) const {
    const Value *v = Get(key);
    return v && v->type == String ? v->s : def;
  }
  double Num(const char *key, double def = 0) const {
    const Value *v = Get(key);
    return v && v->type == Number ? v->n : def;
  }
  bool Flag(const char *key, bool def = false) const {
    const Value *v = Get(key);
    return v && v->type == Bool ? v->b : def;
  }
  std::vector<std::string> Strs(const char *key) const {
    std::vector<std::string> out;
    const Value *v = Get(key);
    if (v && v->type == Array)
      for (const Value &i : v->items)
        if (i.type == String)
          out.push_back(i.s);
    return out;
  }
};

class JsonParser {
 public:
  static bool Parse(const std::string &text, Value &out, std::string &err) {
    JsonParser p(text);
    p.Skip();
    if (!p.ParseValue(out, 0)) {
      err = p.err_.empty() ? "invalid JSON" : p.err_;
      return false;
    }
    p.Skip();
    if (p.pos_ != text.size()) {
      err = "text after the JSON";
      return false;
    }
    return true;
  }

 private:
  explicit JsonParser(const std::string &t) : t_(t) {}
  const std::string &t_;
  size_t pos_ = 0;
  std::string err_;

  void Skip() {
    while (pos_ < t_.size() && (t_[pos_] == ' ' || t_[pos_] == '\t' || t_[pos_] == '\n' || t_[pos_] == '\r'))
      ++pos_;
  }
  bool Fail(const char *m) {
    if (err_.empty())
      err_ = m;
    return false;
  }
  bool Lit(const char *w) {
    const size_t n = std::strlen(w);
    if (t_.compare(pos_, n, w) != 0)
      return Fail("invalid JSON");
    pos_ += n;
    return true;
  }
  static void Utf8(std::string &s, uint32_t c) {
    if (c < 0x80) {
      s += char(c);
    } else if (c < 0x800) {
      s += char(0xC0 | (c >> 6));
      s += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      s += char(0xE0 | (c >> 12));
      s += char(0x80 | ((c >> 6) & 0x3F));
      s += char(0x80 | (c & 0x3F));
    } else {
      s += char(0xF0 | (c >> 18));
      s += char(0x80 | ((c >> 12) & 0x3F));
      s += char(0x80 | ((c >> 6) & 0x3F));
      s += char(0x80 | (c & 0x3F));
    }
  }
  bool Hex4(uint32_t &v) {
    if (pos_ + 4 > t_.size())
      return Fail("bad \\u escape");
    v = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = t_[pos_++];
      v <<= 4;
      if (c >= '0' && c <= '9')
        v |= uint32_t(c - '0');
      else if (c >= 'a' && c <= 'f')
        v |= uint32_t(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F')
        v |= uint32_t(c - 'A' + 10);
      else
        return Fail("bad \\u escape");
    }
    return true;
  }
  bool ParseString(std::string &out) {
    if (pos_ >= t_.size() || t_[pos_] != '"')
      return Fail("string expected");
    ++pos_;
    out.clear();
    while (pos_ < t_.size()) {
      const unsigned char c = static_cast<unsigned char>(t_[pos_++]);
      if (c == '"')
        return true;
      if (c < 0x20)
        return Fail("control character in a string");
      if (c != '\\') {
        out += char(c);
        continue;
      }
      if (pos_ >= t_.size())
        break;
      const char e = t_[pos_++];
      switch (e) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          uint32_t u = 0;
          if (!Hex4(u))
            return false;
          if (u >= 0xD800 && u < 0xDC00) {  // a surrogate pair
            uint32_t lo = 0;
            if (t_.compare(pos_, 2, "\\u") != 0)
              return Fail("bad surrogate");
            pos_ += 2;
            if (!Hex4(lo) || lo < 0xDC00 || lo > 0xDFFF)
              return Fail("bad surrogate");
            u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
          } else if (u >= 0xDC00 && u <= 0xDFFF) {
            return Fail("bad surrogate");
          }
          Utf8(out, u);
          break;
        }
        default: return Fail("bad escape");
      }
      if (out.size() > (1u << 20))
        return Fail("string too long");
    }
    return Fail("string not closed");
  }
  bool ParseValue(Value &v, int depth) {
    if (depth > 12)
      return Fail("too deep");
    Skip();
    if (pos_ >= t_.size())
      return Fail("unexpected end");
    const char c = t_[pos_];
    if (c == '{') {
      ++pos_;
      v.type = Value::Object;
      Skip();
      if (pos_ < t_.size() && t_[pos_] == '}') {
        ++pos_;
        return true;
      }
      for (;;) {
        Skip();
        std::string key;
        if (!ParseString(key))
          return false;
        Skip();
        if (pos_ >= t_.size() || t_[pos_++] != ':')
          return Fail("':' expected");
        Value child;
        if (!ParseValue(child, depth + 1))
          return false;
        v.keys.push_back(std::move(key));
        v.items.push_back(std::move(child));
        Skip();
        if (pos_ >= t_.size())
          return Fail("unexpected end");
        if (t_[pos_] == ',') {
          ++pos_;
          continue;
        }
        if (t_[pos_] == '}') {
          ++pos_;
          return true;
        }
        return Fail("',' or '}' expected");
      }
    }
    if (c == '[') {
      ++pos_;
      v.type = Value::Array;
      Skip();
      if (pos_ < t_.size() && t_[pos_] == ']') {
        ++pos_;
        return true;
      }
      for (;;) {
        Value child;
        if (!ParseValue(child, depth + 1))
          return false;
        v.items.push_back(std::move(child));
        if (v.items.size() > 100000)
          return Fail("array too long");
        Skip();
        if (pos_ >= t_.size())
          return Fail("unexpected end");
        if (t_[pos_] == ',') {
          ++pos_;
          continue;
        }
        if (t_[pos_] == ']') {
          ++pos_;
          return true;
        }
        return Fail("',' or ']' expected");
      }
    }
    if (c == '"') {
      v.type = Value::String;
      return ParseString(v.s);
    }
    if (c == 't') {
      v.type = Value::Bool;
      v.b = true;
      return Lit("true");
    }
    if (c == 'f') {
      v.type = Value::Bool;
      v.b = false;
      return Lit("false");
    }
    if (c == 'n') {
      v.type = Value::Null;
      return Lit("null");
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
      const size_t start = pos_;
      while (pos_ < t_.size() && (std::strchr("+-.eE", t_[pos_]) || (t_[pos_] >= '0' && t_[pos_] <= '9')))
        ++pos_;
      char *end = nullptr;
      const std::string num = t_.substr(start, pos_ - start);
      v.type = Value::Number;
      v.n = std::strtod(num.c_str(), &end);
      return end && *end == '\0' ? true : Fail("bad number");
    }
    return Fail("invalid JSON");
  }
};

// ---- SHA-256 --------------------------------------------------------------------------------------------------

class Sha256 {
 public:
  Sha256() { Reset(); }
  void Update(const uint8_t *data, size_t size) {
    total_ += size;
    while (size) {
      const size_t take = std::min<size_t>(64 - used_, size);
      std::memcpy(buf_ + used_, data, take);
      used_ += take;
      data += take;
      size -= take;
      if (used_ == 64) {
        Block(buf_);
        used_ = 0;
      }
    }
  }
  std::string Hex() {
    const uint64_t bits = total_ * 8;
    const uint8_t one = 0x80, zero = 0;
    Update(&one, 1);
    while (used_ != 56)
      Update(&zero, 1);
    uint8_t len[8];
    for (int i = 0; i < 8; ++i)
      len[i] = uint8_t(bits >> (56 - 8 * i));
    Update(len, 8);
    char out[65];
    for (int i = 0; i < 8; ++i)
      std::snprintf(out + i * 8, 9, "%08x", h_[i]);
    return std::string(out, 64);
  }
  static std::string Of(const std::vector<uint8_t> &bytes) {
    Sha256 s;
    s.Update(bytes.data(), bytes.size());
    return s.Hex();
  }

 private:
  uint32_t h_[8];
  uint8_t buf_[64];
  size_t used_ = 0;
  uint64_t total_ = 0;
  void Reset() {
    static const uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::memcpy(h_, init, sizeof h_);
  }
  static uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void Block(const uint8_t *p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) |
             uint32_t(p[i * 4 + 3]);
    for (int i = 16; i < 64; ++i) {
      const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
    for (int i = 0; i < 64; ++i) {
      const uint32_t t1 = h + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      h = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
    }
    h_[0] += a, h_[1] += b, h_[2] += c, h_[3] += d, h_[4] += e, h_[5] += f, h_[6] += g, h_[7] += h;
  }
};

// ---- the entries -----------------------------------------------------------------------------------------------

struct Entry {
  std::string id, name, author, version;
  std::vector<std::string> types, tags, pics;  // pics: up to kMaxPics relative paths
  uint64_t size = 0;
  std::string sha256;  // 64 lowercase hex characters
  std::string url;     // the file, relative to the repository
  uint64_t downloads = 0;
  int upvotes = 0;
  std::string created, updated, description;
  std::string preview;  // thumbnail, relative path ("" = none)
  uint64_t preview_size = 0;
  std::string original_creator, port_version, notes;
  size_t repo = 0;  // index in the list the entry came from (set by the caller)

  bool HasType(const char *t) const { return std::find(types.begin(), types.end(), t) != types.end(); }
  // The Mod Maker's own kinds: the launcher leaves them to it (and the other way round for the .svrmod kinds).
  bool ForModMaker() const { return HasType("caw") || HasType("logo"); }
  uint64_t MaxBytes() const { return HasType("caw") ? kMaxCawBytes : kMaxModBytes; }
};

struct Index {
  std::string name;
  std::vector<Entry> entries;
  int skipped = 0;  // entries refused by the checks (bad field, private, too big...)
};

inline std::string Lower(std::string s) {
  for (char &c : s)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// A path inside the repository: plain characters, no "..", no "\", no ":", not absolute, no empty parts.
inline bool SafeRelPath(const std::string &p) {
  if (p.empty() || p.size() > 200 || p.front() == '/' || p.back() == '/')
    return false;
  size_t start = 0;
  for (size_t i = 0; i <= p.size(); ++i) {
    if (i == p.size() || p[i] == '/') {
      const std::string part = p.substr(start, i - start);
      if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ')
        return false;
      start = i + 1;
      continue;
    }
    const unsigned char c = static_cast<unsigned char>(p[i]);
    if (!(std::isalnum(c) || c == '.' || c == '_' || c == '-' || c == ' ' || c == '(' || c == ')' || c == '+' || c == ','))
      return false;
  }
  return true;
}

inline bool SafeId(const std::string &id) {
  if (id.empty() || id.size() > 80)
    return false;
  for (unsigned char c : id)
    if (!(std::isalnum(c) || c == '.' || c == '_' || c == '-'))
      return false;
  return id != "." && id != "..";
}

inline bool IsHex64(const std::string &s) {
  if (s.size() != 64)
    return false;
  for (unsigned char c : s)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
      return false;
  return true;
}

// A text field shown on screen: limited length, no control characters (the text is shown as it is, never run).
inline std::string CleanText(const std::string &s, size_t max) {
  std::string out;
  for (unsigned char c : s) {
    if (out.size() >= max)
      break;
    out += (c < 0x20 && c != '\n') ? ' ' : char(c);
  }
  return out;
}

// One entry from the JSON; false = refused (the reason in `why`).
inline bool ReadEntry(const Value &v, Entry &e, std::string &why) {
  if (v.type != Value::Object) {
    why = "not an object";
    return false;
  }
  if (v.Flag("private")) {
    why = "private";  // made from the player's own disc: never listed
    return false;
  }
  e.id = v.Str("id");
  if (!SafeId(e.id)) {
    why = "bad id";
    return false;
  }
  e.name = CleanText(v.Str("name"), 80);
  e.author = CleanText(v.Str("author"), 60);
  if (e.name.empty()) {
    why = "no name";
    return false;
  }
  e.version = CleanText(v.Str("version"), 24);
  e.types = v.Strs("types");
  const std::string one = v.Str("type");
  if (e.types.empty() && !one.empty())
    e.types.push_back(one);
  for (std::string &t : e.types)
    t = Lower(CleanText(t, 24));
  if (e.types.empty() || e.types.size() > 8) {
    why = "no type";
    return false;
  }
  e.tags = v.Strs("tags");
  if (e.tags.size() > 16)
    e.tags.resize(16);
  for (std::string &t : e.tags)
    t = CleanText(t, 30);
  const double size = v.Num("size", -1);
  if (size <= 0 || size > double(e.MaxBytes())) {
    why = "size outside the limit";
    return false;
  }
  e.size = uint64_t(size);
  e.sha256 = Lower(v.Str("sha256"));
  if (!IsHex64(e.sha256)) {
    why = "no valid sha256";
    return false;
  }
  e.url = v.Str("url");
  if (!SafeRelPath(e.url)) {
    why = "unsafe url";
    return false;
  }
  const std::string lu = Lower(e.url);
  auto ends = [&](const char *x) {
    const size_t n = std::strlen(x);
    return lu.size() > n && lu.compare(lu.size() - n, n, x) == 0;
  };
  const bool ext_ok = e.HasType("caw") ? ends(".wwe12caw") : e.HasType("logo") ? ends(".wwe12logo") : ends(".svrmod");
  if (!ext_ok) {
    why = "file type not accepted";
    return false;
  }
  e.downloads = uint64_t(std::max(0.0, v.Num("downloads")));
  e.upvotes = int(std::clamp(v.Num("upvotes"), 0.0, 1e9));
  e.created = CleanText(v.Str("created", v.Str("date")), 32);
  e.updated = CleanText(v.Str("updated"), 32);
  e.description = CleanText(v.Str("description"), 2000);
  e.original_creator = CleanText(v.Str("original_creator"), 60);
  e.port_version = CleanText(v.Str("port_version"), 24);
  e.notes = CleanText(v.Str("notes"), 400);
  e.preview = v.Str("preview");
  if (!e.preview.empty() && !SafeRelPath(e.preview))
    e.preview.clear();  // a bad thumbnail does not hide the mod, it only has no picture
  e.preview_size = uint64_t(std::max(0.0, v.Num("preview_size")));
  if (e.preview_size > kMaxPreviewBytes)
    e.preview.clear();
  for (const std::string &p : v.Strs("pics"))
    if (SafeRelPath(p) && e.pics.size() < kMaxPics)
      e.pics.push_back(p);
  const std::string big = v.Str("picture");
  if (!big.empty() && SafeRelPath(big) && e.pics.size() < kMaxPics)
    e.pics.insert(e.pics.begin(), big);
  return true;
}

inline bool ParseIndex(const std::string &text, Index &out, std::string &err) {
  out = Index{};
  if (text.size() > kMaxIndexBytes) {
    err = "index too big";
    return false;
  }
  Value root;
  if (!JsonParser::Parse(text, root, err))
    return false;
  if (root.type != Value::Object || root.Num("format", 0) != 1) {
    err = "unknown index format";
    return false;
  }
  out.name = CleanText(root.Str("name"), 60);
  const Value *list = root.Get("entries");
  if (!list || list->type != Value::Array) {
    err = "no entries";
    return false;
  }
  std::vector<std::string> seen;
  for (const Value &v : list->items) {
    if (out.entries.size() >= kMaxEntries) {
      ++out.skipped;
      continue;
    }
    Entry e;
    std::string why;
    if (!ReadEntry(v, e, why) || std::find(seen.begin(), seen.end(), e.id) != seen.end()) {
      ++out.skipped;
      continue;
    }
    seen.push_back(e.id);
    out.entries.push_back(std::move(e));
  }
  return true;
}

// ---- the repositories ---------------------------------------------------------------------------------------------

struct Repo {
  std::string name;
  // https://raw.githubusercontent.com/<account>/<repository>/<branch> (no trailing '/'), or, for the test, a local
  // folder (local = true).
  std::string base;
  bool local = false;
};

// The repositories the player may read: written HERE, never typed by the player (a faked link must not pass for
// official). Mods: github.com/iMrBurn/wwe12-community-mods (created by the project's owner, 2026-12-07).
// CAWs (the Mod Maker): github.com/Python840/CAWchive, to be added by the Mod Maker once it has its first batch.
//
// Test: the environment variable WWE12_DISCOVERY_DIR names a folder with index.json (and the files it lists): it is
// read like a repository, without any network.
inline std::vector<Repo> Repos() {
  std::vector<Repo> r;
  if (const char *dir = std::getenv("WWE12_DISCOVERY_DIR"); dir && *dir) {
    r.push_back({"Test repository (local folder)", dir, true});  // (alone: a test never touches the network)
    return r;
  }
  r.push_back({"WWE '12 community mods", "https://raw.githubusercontent.com/iMrBurn/wwe12-community-mods/main", false});
  return r;
}

inline std::wstring Widen(const std::string &s) {
  if (s.empty())
    return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring w(size_t(std::max(n, 0)), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
  return w;
}

// ---- reading a file of a repository ---------------------------------------------------------------------------------

// `rel` is checked here (SafeRelPath) whatever the caller did. At most max_bytes are accepted (a longer reply is
// cut and refused). Local test repository: the file is read from the folder. Network: HTTPS GET to
// raw.githubusercontent.com only, redirects refused, status 200 only.
inline bool Fetch(const Repo &repo, const std::string &rel, uint64_t max_bytes, std::vector<uint8_t> &out,
                  std::string &err, std::atomic<float> *progress = nullptr) {
  out.clear();
  if (!SafeRelPath(rel)) {
    err = "unsafe path";
    return false;
  }
  if (repo.local) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path file = fs::path(std::u8string(repo.base.begin(), repo.base.end())) / fs::path(std::u8string(rel.begin(), rel.end()));
    const uintmax_t size = fs::file_size(file, ec);
    if (ec) {
      err = "file not found";
      return false;
    }
    if (size > max_bytes) {
      err = "file too big";
      return false;
    }
    std::ifstream f(file, std::ios::binary);
    out.resize(size_t(size));
    f.read(reinterpret_cast<char *>(out.data()), std::streamsize(size));
    if (!f) {
      out.clear();
      err = "cannot read the file";
      return false;
    }
    if (progress)
      *progress = 1.0f;
    return true;
  }
  static const char kHost[] = "https://raw.githubusercontent.com/";
  if (repo.base.compare(0, sizeof(kHost) - 1, kHost) != 0) {
    err = "this repository is not on raw.githubusercontent.com";
    return false;
  }
  const std::wstring url = Widen(repo.base + "/" + rel);
  URL_COMPONENTS uc{sizeof(uc)};
  wchar_t host[256], path[2048];
  uc.lpszHostName = host;
  uc.dwHostNameLength = 256;
  uc.lpszUrlPath = path;
  uc.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS ||
      std::wstring(host) != L"raw.githubusercontent.com") {
    err = "bad address";
    return false;
  }
  HINTERNET session = WinHttpOpen(L"WWE12-PC-Discovery", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                  WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) {
    err = "network not available";
    return false;
  }
  WinHttpSetTimeouts(session, 15000, 15000, 30000, 60000);
  DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
  bool ok = false;
  HINTERNET conn = WinHttpConnect(session, host, uc.nPort, 0);
  HINTERNET req = conn ? WinHttpOpenRequest(conn, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                       : nullptr;
  if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
      WinHttpReceiveResponse(req, nullptr)) {
    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &sz, WINHTTP_NO_HEADER_INDEX);
    wchar_t lenbuf[32];
    DWORD lensz = sizeof(lenbuf);
    uint64_t total = 0;
    if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, lenbuf, &lensz,
                            WINHTTP_NO_HEADER_INDEX))
      total = _wcstoui64(lenbuf, nullptr, 10);
    if (status != 200) {
      err = status == 404 ? "not found (HTTP 404)" : status == 403 || status == 429 ? "GitHub refuses for now (HTTP " + std::to_string(status) + "), try later" : "HTTP " + std::to_string(status);
    } else if (total > max_bytes) {
      err = "file too big";
    } else {
      ok = true;
      for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req, &avail)) {
          ok = false;
          err = "connection lost";
          break;
        }
        if (!avail)
          break;
        if (out.size() + avail > max_bytes) {
          ok = false;
          err = "file too big";
          break;
        }
        const size_t at = out.size();
        out.resize(at + avail);
        DWORD got = 0;
        if (!WinHttpReadData(req, out.data() + at, avail, &got)) {
          ok = false;
          err = "connection lost";
          break;
        }
        out.resize(at + got);
        if (progress && total)
          *progress = float(double(out.size()) / double(total));
      }
      if (ok && total && out.size() != total) {
        ok = false;
        err = "incomplete download";
      }
    }
  } else {
    err = "cannot reach GitHub (offline?)";
  }
  if (req)
    WinHttpCloseHandle(req);
  if (conn)
    WinHttpCloseHandle(conn);
  WinHttpCloseHandle(session);
  if (!ok)
    out.clear();
  return ok;
}

// The file of an entry, checked: real size = the index's, SHA-256 = the index's. Nothing is accepted otherwise.
inline bool FetchChecked(const Repo &repo, const Entry &e, std::vector<uint8_t> &out, std::string &err,
                         std::atomic<float> *progress = nullptr) {
  if (!Fetch(repo, e.url, e.MaxBytes(), out, err, progress))
    return false;
  if (out.size() != e.size) {
    out.clear();
    err = "the size is not the one in the index";
    return false;
  }
  if (Sha256::Of(out) != e.sha256) {
    out.clear();
    err = "the checksum (SHA-256) is not the one in the index: the file was refused";
    return false;
  }
  return true;
}

// ---- the player's consent -------------------------------------------------------------------------------------------

// One small file beside the program (not a wwe12.toml key): "accepted=1". Shared by the launcher and the Mod Maker.
inline std::filesystem::path ConsentFile(const std::filesystem::path &exe_dir) { return exe_dir / "community_consent.txt"; }

inline bool ConsentGiven(const std::filesystem::path &exe_dir) {
  std::ifstream in(ConsentFile(exe_dir));
  std::string line;
  while (std::getline(in, line))
    if (line.rfind("accepted=1", 0) == 0)
      return true;
  return false;
}

inline void SetConsent(const std::filesystem::path &exe_dir, bool on) {
  std::error_code ec;
  if (!on) {
    std::filesystem::remove(ConsentFile(exe_dir), ec);
    return;
  }
  std::ofstream(ConsentFile(exe_dir), std::ios::trunc) << "accepted=1\n";
}

}  // namespace community
