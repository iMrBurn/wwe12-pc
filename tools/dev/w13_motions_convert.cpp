// WWE '13 motions -> a WWE '12 motions mod (mods\.svrmods\Motions\<mod>\<number>.high / .m3), read only, from the
// player's own files (nothing of a game goes into the repository). Made for the announcers' table climb (2.0,
// docs/etude_foule_armes_et_table_commentateurs_2_0.md): WWE '13's 1400 / 1401 / 1403 (mot01.pac ZMOT/CA06, top 94).
//  - <number>.high: the motion's full record as WWE '13 has it (the pack numbers it and makes it "ZLIB": superstar_pack);
//  - <number>.m3: its m3.pac rows made WWE '12's (m3_params::FromOther), events WWE '12 never uses left out.
// w13_motions_convert <WWE '13 m3.pac, unpacked> <WWE '12 m3.pac> <out folder> <from>:<to>:<full record file> ...
// (the full records are cut out beforehand: two different motions share number 1400 in WWE '13 - CA06 the climb, CA90
// another one - so the record is given, not looked up)
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "../../port/src/modmaker/m3_params.h"

using Bytes = std::vector<uint8_t>;

static Bytes ReadFile(const std::string &p) {
  std::ifstream f(p, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(f), {});
}
static bool WriteFile(const std::string &p, const Bytes &b) {
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
  return bool(f);
}

int main(int argc, char **argv) {
  if (argc < 5) {
    std::fprintf(stderr, "w13_motions_convert <w13 m3 (unpacked)> <w12 m3> <out> <from>:<to>:<record> ...\n");
    return 1;
  }
  const Bytes m3_13 = ReadFile(argv[1]), m3_12 = ReadFile(argv[2]);
  const std::string out = argv[3];
  const auto known = m3_params::KnownEvents(m3_12);
  std::printf("m3 WWE '13 %zu bytes, WWE '12 %zu bytes, %zu event kinds known\n", m3_13.size(), m3_12.size(), known.size());
  for (int i = 4; i < argc; ++i) {
    const std::string a = argv[i];
    const size_t c1 = a.find(':'), c2 = a.find(':', c1 + 1);
    if (c1 == std::string::npos || c2 == std::string::npos)
      return 1;
    const int from = std::atoi(a.substr(0, c1).c_str()), to = std::atoi(a.substr(c1 + 1, c2 - c1 - 1).c_str());
    const Bytes high = ReadFile(a.substr(c2 + 1));
    m3_params::Rows rows = m3_params::FromOther(m3_13, from);
    const int dropped = m3_params::DropUnknownEvents(rows, known);
    std::string tables;
    for (const auto &[name, r] : rows.rows)
      tables += " " + name + "x" + std::to_string(r.size());
    std::printf("%d -> %d: record %zu bytes, rows%s, events %zu (%d dropped)\n", from, to, high.size(), tables.c_str(),
                rows.events.size(), dropped);
    if (high.size() < 0x70 || !WriteFile(out + "/" + std::to_string(to) + ".high", high))
      return 2;
    if (!rows.empty() && !WriteFile(out + "/" + std::to_string(to) + ".m3", m3_params::Write(rows)))
      return 3;
  }
  return 0;
}
