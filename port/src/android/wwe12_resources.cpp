// Android and iPhone: the Windows exe's resources (RCDATA 101 = PlayStation button icons, 102 = WWE '13's
// I Quit / Special Guest Referee motions and HUD images; port/res/wwe12.rc.in) put in the library (Android)
// or the executable (iOS), so the phone has the same game as the PC. FindResourceW & co. of
// compat/windows.h read them from here.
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

__asm__(
    WWE12_RES_SECTION
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res101_begin") "\n"
    WWE12_RES_SYM("wwe12_res101_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/ps3_buttons.bin\"\n"
    ".global " WWE12_RES_SYM("wwe12_res101_end") "\n"
    WWE12_RES_SYM("wwe12_res101_end") ":\n"
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res102_begin") "\n"
    WWE12_RES_SYM("wwe12_res102_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/iquit13.bin\"\n"
    ".global " WWE12_RES_SYM("wwe12_res102_end") "\n"
    WWE12_RES_SYM("wwe12_res102_end") ":\n"
#if defined(WWE12_IOS)
    // iPhone: 103-105 are the PC exe's (SvR 2011's ECW arena, the 17 briefcase entrances, the cash-in
    // scene; port/res/wwe12.rc.in). 201 / 202 are the iPhone's own: the pipelines and vertex declarations
    // a developer's PC has met, which the PC zip and the APK ship as files beside the game; an app bundle
    // is read-only, so wwe12_ios.cpp writes them into Documents, the game folder on iOS.
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res103_begin") "\n"
    WWE12_RES_SYM("wwe12_res103_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/ecw_svr11.bin\"\n"
    ".global " WWE12_RES_SYM("wwe12_res103_end") "\n"
    WWE12_RES_SYM("wwe12_res103_end") ":\n"
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res104_begin") "\n"
    WWE12_RES_SYM("wwe12_res104_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/mitb_2k25.bin\"\n"
    ".global " WWE12_RES_SYM("wwe12_res104_end") "\n"
    WWE12_RES_SYM("wwe12_res104_end") ":\n"
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res105_begin") "\n"
    WWE12_RES_SYM("wwe12_res105_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/cashin_2k25.bin\"\n"
    ".global " WWE12_RES_SYM("wwe12_res105_end") "\n"
    WWE12_RES_SYM("wwe12_res105_end") ":\n"
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res201_begin") "\n"
    WWE12_RES_SYM("wwe12_res201_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/pipelines_seed.w12p\"\n"
    ".global " WWE12_RES_SYM("wwe12_res201_end") "\n"
    WWE12_RES_SYM("wwe12_res201_end") ":\n"
    ".balign 16\n"
    ".global " WWE12_RES_SYM("wwe12_res202_begin") "\n"
    WWE12_RES_SYM("wwe12_res202_begin") ":\n"
    ".incbin \"" WWE12_RES_DIR "/declarations_seed.w12d\"\n"
    ".global " WWE12_RES_SYM("wwe12_res202_end") "\n"
    WWE12_RES_SYM("wwe12_res202_end") ":\n"
#endif
    ".text\n");

extern "C" const uint8_t wwe12_res101_begin[], wwe12_res101_end[], wwe12_res102_begin[], wwe12_res102_end[];
#if defined(WWE12_IOS)
extern "C" const uint8_t wwe12_res103_begin[], wwe12_res103_end[],
    wwe12_res104_begin[], wwe12_res104_end[],
    wwe12_res105_begin[], wwe12_res105_end[],
    wwe12_res201_begin[], wwe12_res201_end[],
    wwe12_res202_begin[], wwe12_res202_end[];
#endif

const Wwe12Resource *Wwe12AndroidResource(int id) {
  static const Wwe12Resource r101{wwe12_res101_begin, DWORD(wwe12_res101_end - wwe12_res101_begin)};
  static const Wwe12Resource r102{wwe12_res102_begin, DWORD(wwe12_res102_end - wwe12_res102_begin)};
  if (id == 101)
    return &r101;
  if (id == 102)
    return &r102;
#if defined(WWE12_IOS)
  static const Wwe12Resource r103{wwe12_res103_begin, DWORD(wwe12_res103_end - wwe12_res103_begin)};
  if (id == 103)
    return &r103;
  static const Wwe12Resource r104{wwe12_res104_begin, DWORD(wwe12_res104_end - wwe12_res104_begin)};
  if (id == 104)
    return &r104;
  static const Wwe12Resource r105{wwe12_res105_begin, DWORD(wwe12_res105_end - wwe12_res105_begin)};
  if (id == 105)
    return &r105;
  static const Wwe12Resource r201{wwe12_res201_begin, DWORD(wwe12_res201_end - wwe12_res201_begin)};
  if (id == 201)
    return &r201;
  static const Wwe12Resource r202{wwe12_res202_begin, DWORD(wwe12_res202_end - wwe12_res202_begin)};
  if (id == 202)
    return &r202;
#endif
  return nullptr;  // 1 = the exe's icon: none here
}
