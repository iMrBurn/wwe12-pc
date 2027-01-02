// Android and iPhone: the Windows exe's resources (port/res/wwe12.rc.in) put in the library (Android) or
// the executable (iOS), so the phone has the same game as the PC. FindResourceW & co. of compat/windows.h
// read them from here. A resource added to wwe12.rc.in goes in the two lists below, and in OBJECT_DEPENDS
// of cmake/android.cmake and cmake/ios.cmake.
#include <cstddef>
#include <cstdint>

#include "windows.h"

#ifndef WWE12_RES_DIR
#error "WWE12_RES_DIR is set by cmake/android.cmake or cmake/ios.cmake"
#endif

// Mach-O (iOS) names its read-only section differently and puts a '_' before every C symbol.
#if defined(__APPLE__)
#define WWE12_RES_SECTION ".section __TEXT,__const\n"
#define WWE12_RES_SYM(name) "_" name
#else
#define WWE12_RES_SECTION ".section .rodata\n"
#define WWE12_RES_SYM(name) name
#endif

#define WWE12_RES_DATA(id, file)                                \
  ".balign 16\n"                                                \
  ".global " WWE12_RES_SYM("wwe12_res" #id "_begin") "\n"       \
  WWE12_RES_SYM("wwe12_res" #id "_begin") ":\n"                 \
  ".incbin \"" WWE12_RES_DIR "/" file "\"\n"                    \
  ".global " WWE12_RES_SYM("wwe12_res" #id "_end") "\n"         \
  WWE12_RES_SYM("wwe12_res" #id "_end") ":\n"

__asm__(
    WWE12_RES_SECTION
    WWE12_RES_DATA(101, "ps3_buttons.bin")  // PlayStation button icons
    WWE12_RES_DATA(102, "iquit13.bin")      // WWE '13's I Quit / Special Guest Referee motions and HUD images
    WWE12_RES_DATA(103, "ecw_svr11.bin")    // SvR 2011's ECW arena
    WWE12_RES_DATA(104, "mitb_2k25.bin")    // the Money in the Bank briefcase entrances
    WWE12_RES_DATA(105, "cashin_2k25.bin")  // the briefcase cash-in scene
    WWE12_RES_DATA(106, "chamber_2k19.bin") // the Elimination Chamber's door scenes
#if defined(WWE12_IOS)
    // 201 / 202 (iPhone only, not in wwe12.rc.in): the pipelines and vertex declarations a developer's PC has
    // already met (pso_recorder.cpp, svr_resources.cpp). The PC zip and the APK ship them as files; the
    // iPhone's executable carries them and wwe12_ios.cpp writes them into Documents. No game data.
    WWE12_RES_DATA(201, "pipelines_seed.w12p")
    WWE12_RES_DATA(202, "declarations_seed.w12d")
#endif
    ".text\n");

#define WWE12_RES_CASE(id)                                                                        \
  case id: {                                                                                      \
    extern const uint8_t begin##id[] __asm__(WWE12_RES_SYM("wwe12_res" #id "_begin"));            \
    extern const uint8_t end##id[] __asm__(WWE12_RES_SYM("wwe12_res" #id "_end"));                \
    static const Wwe12Resource r{begin##id, DWORD(end##id - begin##id)};                          \
    return &r;                                                                                    \
  }

const Wwe12Resource *Wwe12AndroidResource(int id) {
  switch (id) {
    WWE12_RES_CASE(101)
    WWE12_RES_CASE(102)
    WWE12_RES_CASE(103)
    WWE12_RES_CASE(104)
    WWE12_RES_CASE(105)
    WWE12_RES_CASE(106)
#if defined(WWE12_IOS)
    WWE12_RES_CASE(201)
    WWE12_RES_CASE(202)
#endif
  }
  return nullptr;  // 1 = the exe's icon: none here
}
