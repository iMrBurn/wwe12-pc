// Self-test of port/src/common/community_index.h (no game, no network):
//   cl /std:c++20 /EHsc /I port\src\common tools\dev\community_index_test.cpp /link winhttp.lib
#include <cstdio>

#include "community_index.h"

static int g_fail = 0;
#define CHECK(x) \
  do { \
    if (!(x)) { \
      std::printf("FAIL line %d: %s\n", __LINE__, #x); \
      ++g_fail; \
    } \
  } while (0)

int main() {
  using namespace community;
  const std::string abc = "abc";
  CHECK(Sha256::Of(std::vector<uint8_t>(abc.begin(), abc.end())) ==
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(Sha256::Of({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  std::vector<uint8_t> big(1000000, 'a');
  CHECK(Sha256::Of(big) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

  CHECK(SafeRelPath("mods/a.svrmod"));
  CHECK(!SafeRelPath("../a.svrmod"));
  CHECK(!SafeRelPath("mods/../a"));
  CHECK(!SafeRelPath("/etc/a"));
  CHECK(!SafeRelPath("mods\\a"));
  CHECK(!SafeRelPath("c:/a"));
  CHECK(!SafeRelPath("mods//a"));
  CHECK(!SafeRelPath(""));

  const char *good =
      "{\"format\":1,\"name\":\"T\",\"entries\":["
      "{\"id\":\"a\",\"name\":\"A \\u00e9\",\"author\":\"me\",\"types\":[\"superstar\"],\"size\":10,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"mods/a.svrmod\"},"
      "{\"id\":\"p\",\"name\":\"P\",\"types\":[\"superstar\"],\"size\":10,\"private\":true,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"mods/p.svrmod\"},"
      "{\"id\":\"b\",\"name\":\"B\",\"types\":[\"superstar\"],\"size\":10,\"sha256\":\"zz\",\"url\":\"mods/b.svrmod\"},"
      "{\"id\":\"c\",\"name\":\"C\",\"types\":[\"superstar\"],\"size\":99999999999,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"mods/c.svrmod\"},"
      "{\"id\":\"d\",\"name\":\"D\",\"types\":[\"superstar\"],\"size\":10,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"../d.svrmod\"},"
      "{\"id\":\"e\",\"name\":\"E\",\"types\":[\"superstar\"],\"size\":10,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"mods/e.exe\"},"
      "{\"id\":\"w\",\"name\":\"W\",\"type\":\"caw\",\"size\":10,"
      "\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\",\"url\":\"caws/w.wwe12caw\"}]}";
  Index idx;
  std::string err;
  CHECK(ParseIndex(good, idx, err));
  CHECK(idx.entries.size() == 2);  // a and w
  CHECK(idx.skipped == 5);
  CHECK(idx.entries.size() == 2 && idx.entries[0].name == "A \xc3\xa9");
  CHECK(idx.entries.size() == 2 && idx.entries[1].ForModMaker());
  CHECK(!ParseIndex("{\"format\":2,\"entries\":[]}", idx, err));
  CHECK(!ParseIndex("{\"format\":1,\"entries\":[", idx, err));
  CHECK(!ParseIndex("[]", idx, err));
  CHECK(Repos().empty() || std::getenv("WWE12_DISCOVERY_DIR"));

  std::printf(g_fail ? "%d FAILED\n" : "all good\n", g_fail);
  return g_fail ? 1 : 0;
}
