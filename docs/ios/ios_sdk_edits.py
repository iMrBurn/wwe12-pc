#!/usr/bin/env python3
"""iOS edits to the ReXGlue SDK and to plume, run by docs/ios/ios-port.yml after the patches of
port/patches are applied. Usage: ios_sdk_edits.py <sdk dir> <plume dir> <plume_ios.mm>

Every edit asserts its anchor text exists exactly once, so a SDK that moved fails here with the
file and the text, not later in the build. Based on the edits of Ke619's SvR 2011 iOS port
(github.com/Ke619/WWE-SvR11-IOS, .github/workflows/ios-port.yml), re-anchored on our patched SDK.
The anchors were checked on a copy of recomp/rexglue-sdk (commit c94f5eb + port/patches).
"""
import re
import shutil
import sys
from pathlib import Path

sdk, plume, plume_ios = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])

TARGET_COND = "#if defined(__APPLE__)\n#include <TargetConditionals.h>\n#endif\n"


def read(p):
    return Path(p).read_text(encoding="utf-8")


def write(p, s):
    Path(p).write_text(s, encoding="utf-8", newline="\n")


def replace_once(path, old, new, what):
    s = read(path)
    assert s.count(old) == 1, f"{what}: anchor found {s.count(old)} times in {path}: {old!r}"
    write(path, s.replace(old, new))
    print("ok:", what)


def prepend(path, text, what):
    write(path, text + read(path))
    print("ok:", what)


# MoltenVK: no AppKit on iOS.
replace_once(sdk / "thirdparty/moltenvk/Common/CMakeLists.txt",
             "find_library(APPKIT_LIBRARY AppKit REQUIRED)\n",
             "if(NOT IOS)\nfind_library(APPKIT_LIBRARY AppKit REQUIRED)\nendif()\n",
             "moltenvk: AppKit not on iOS")

# Thread id: pthread_gettid_np is Android's. (Upstream macOS builds do not have this line in our
# SDK; the edit applies only when it is there.)
p = sdk / "src/core/threading_posix.cpp"
s = read(p)
old = "return pthread_gettid_np(thread_);"
if s.count(old) == 1:
    write(p, s.replace(old, "return [&]{ uint64_t t__ = 0; pthread_threadid_np(thread_, &t__); "
                            "return static_cast<pid_t>(t__); }();"))
    print("ok: threading_posix thread id")
else:
    print("skip: threading_posix thread id (anchor not present)")

# No mach/mach_vm.h on iOS: vm_region_64 does the same job.
write(sdk / "src/core/ios_mach_vm_shim.h", """// iOS: the SDK has no mach/mach_vm.h; vm_region_64 does the same job.
#pragma once
#include <mach/mach.h>
#include <mach/mach_init.h>
#include <mach/vm_map.h>
#include <mach/vm_region.h>
static inline kern_return_t mach_vm_region(vm_map_t task, mach_vm_address_t* address,
                                           mach_vm_size_t* size, vm_region_flavor_t flavor,
                                           vm_region_info_t info, mach_msg_type_number_t* count,
                                           mach_port_t* object_name) {
  vm_address_t a = static_cast<vm_address_t>(*address);
  vm_size_t s = 0;
  kern_return_t kr = vm_region_64(task, &a, &s, flavor, info, count, object_name);
  *address = a;
  *size = s;
  return kr;
}
""")
replace_once(sdk / "src/core/memory_posix.cpp", "#include <mach/mach_vm.h>",
             '#include "ios_mach_vm_shim.h"', "memory_posix: mach_vm shim")

# The iOS sandbox refuses shm_open, which is how the guest memory (4.5 GB) is created. A plain file
# in the app's tmp folder, deleted at once (the open handle keeps it alive; sparse on APFS).
mem = sdk / "src/core/memory_posix.cpp"
anchor = "#else\n  int oflag;\n  switch (access) {\n"
new = """#elif defined(__APPLE__) && TARGET_OS_IPHONE
  (void)access;
  (void)commit;
  const char* ios_tmp = std::getenv("TMPDIR");
  std::filesystem::path ios_dir = ios_tmp ? ios_tmp : "/tmp";
  std::error_code ios_ec;
  std::filesystem::create_directories(ios_dir, ios_ec);
  std::filesystem::path ios_backing = ios_dir / path.filename();
  int ios_fd = open(ios_backing.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (ios_fd < 0) {
    return kFileMappingHandleInvalid;
  }
  unlink(ios_backing.c_str());
  if (rex_ftruncate64(ios_fd, static_cast<off_t>(length)) != 0) {
    close(ios_fd);
    return kFileMappingHandleInvalid;
  }
  return static_cast<FileMappingHandle>(ios_fd);
"""
replace_once(mem, anchor, new + anchor, "memory_posix: guest memory in a tmp file")
prepend(mem, TARGET_COND + "#include <cstdlib>\n#include <filesystem>\n#include <system_error>\n",
        "memory_posix: includes")

# The app bundle is read-only: the game folder (the "exe folder") is the app's Documents folder.
fs_ = sdk / "src/core/filesystem_posix.cpp"
replace_once(fs_, "std::filesystem::path GetExecutableFolder() {\n",
             "std::filesystem::path GetExecutableFolder() {\n"
             "#if defined(__APPLE__) && TARGET_OS_IPHONE\n"
             "  // [ios] The app bundle is read-only: the game folder is the app's Documents folder.\n"
             '  if (const char* home = std::getenv("HOME")) {\n'
             '    std::filesystem::path docs = std::filesystem::path(home) / "Documents";\n'
             "    std::error_code ec;\n"
             "    std::filesystem::create_directories(docs, ec);\n"
             "    return docs;\n"
             "  }\n"
             "#endif\n", "filesystem: Documents is the exe folder")
prepend(fs_, TARGET_COND + "#include <cstdlib>\n#include <system_error>\n", "filesystem: includes")

# GPU plugin dylibs ship in <bundle>/Frameworks.
gpl = sdk / "src/system/gpu_plugin_loader.cpp"
replace_once(gpl, "  auto path = rex::filesystem::GetExecutableFolder() / PluginFileName(name);\n",
             "#if defined(__APPLE__) && TARGET_OS_IPHONE\n"
             '  auto path = rex::filesystem::GetExecutablePath().parent_path() / "Frameworks" / PluginFileName(name);\n'
             "#else\n"
             "  auto path = rex::filesystem::GetExecutableFolder() / PluginFileName(name);\n"
             "#endif\n", "gpu_plugin_loader: Frameworks")
prepend(gpl, TARGET_COND + "#include <cstdlib>\n#include <system_error>\n", "gpu_plugin_loader: includes")

# SDL must own the iOS entry point (UIApplicationMain): main becomes SDL_main. Without it
# SDL_InitSubSystem(VIDEO) fails and the app exits with code 1. MoltenVK (Metal) has no geometry
# shaders or non-solid fill mode: do not require them.
m = sdk / "src/ui/windowed_app_main_sdl.cpp"
replace_once(m, "#include <rex/ui/windowed_app_context_sdl.h>\n",
             "#include <rex/ui/windowed_app_context_sdl.h>\n\n#if defined(__APPLE__)\n"
             "#include <TargetConditionals.h>\n#if TARGET_OS_IPHONE\n#include <SDL3/SDL_main.h>\n"
             'extern "C" void Wwe12IosLauncherShow(void);\n'
             "#endif\n#endif\n", "windowed_app_main_sdl: SDL_main")
replace_once(m, "  rex::cvar::ApplyEnvironment();\n  rex::InitLoggingEarly();\n",
             "  rex::cvar::ApplyEnvironment();\n#if defined(__APPLE__) && TARGET_OS_IPHONE\n"
             '  rex::cvar::SetFlagByName("vulkan_require_geometry_shader", "false");\n'
             '  rex::cvar::SetFlagByName("vulkan_require_fill_mode_non_solid", "false");\n'
             "  Wwe12IosLauncherShow();  // Play / DLC / Install screen, returns on Play\n#endif\n"
             "  rex::InitLoggingEarly();\n", "windowed_app_main_sdl: MoltenVK features")

# SDL's video driver is "uikit" on iOS ("cocoa" does not exist there).
c = sdk / "src/ui/windowed_app_context_sdl.cpp"
replace_once(c, '    requested_driver = "cocoa";\n',
             '#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE\n    requested_driver = "uikit";\n'
             '#else\n    requested_driver = "cocoa";\n#endif\n', "windowed_app_context_sdl: uikit")
s = read(c)
write(c, TARGET_COND + s)

# The Vulkan runtime lives in <app bundle>/vulkan: look beside the real executable, not Documents.
v = sdk / "src/ui/vulkan/vulkan_moltenvk.cpp"
replace_once(v, "  const fs::path executable_dir = rex::filesystem::GetExecutableFolder();\n",
             "#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE\n"
             "  const fs::path executable_dir = rex::filesystem::GetExecutablePath().parent_path();\n"
             "#else\n  const fs::path executable_dir = rex::filesystem::GetExecutableFolder();\n#endif\n",
             "vulkan_moltenvk: bundle folder")
prepend(v, TARGET_COND, "vulkan_moltenvk: include")

# REXGLUE_ROOT only exists in the SDK's own scope: used from the game's target it is empty and the
# post-build copy of MoltenVK_icd.json looks for /cmake/MoltenVK_icd.json. The file sits next to
# rexglue_helpers.cmake.
replace_once(sdk / "cmake/rexglue_helpers.cmake",
             'set(_rexglue_moltenvk_icd "${REXGLUE_ROOT}/cmake/MoltenVK_icd.json")',
             'set(_rexglue_moltenvk_icd "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/MoltenVK_icd.json")',
             "rexglue_helpers: MoltenVK_icd.json next to the helpers")

# plume: no Metal backend on iOS (Vulkan only), UIKit window wrapper instead of AppKit's.
pc = plume / "CMakeLists.txt"
s = read(pc)
pat = re.compile(r"if\(APPLE\)\n(\s+list\(APPEND PLUME_SOURCES\n\s+plume_metal\.cpp)")
assert len(pat.findall(s)) == 1, "plume: APPLE source list anchor"
s = pat.sub(lambda mo: "if(APPLE AND NOT IOS)\n" + mo.group(1), s, count=1)
s += "\nif(IOS)\n  target_sources(plume PRIVATE plume_ios.mm)\nendif()\n"
write(pc, s)
shutil.copy(plume_ios, plume / "plume_ios.mm")
print("ok: plume: no Metal, plume_ios.mm")

# plume starts Vulkan with a bare dlopen("libvulkan.dylib"): on macOS the game relaunches itself with
# DYLD_LIBRARY_PATH for that, which iOS forbids. Load the MoltenVK of the app bundle by its full
# path instead and hand its vkGetInstanceProcAddr to volk (no Vulkan loader, no ICD file needed).
pv = plume / "plume_vulkan.cpp"
old = "#else\n        VkResult res = volkInitialize();\n#endif\n"
new = r"""#elif defined(__APPLE__) && TARGET_OS_IPHONE
        VkResult res = VK_ERROR_INITIALIZATION_FAILED;
        {
            uint32_t exeSize = 0;
            _NSGetExecutablePath(nullptr, &exeSize);
            std::string exePath(exeSize, '\0');
            if (_NSGetExecutablePath(exePath.data(), &exeSize) == 0) {
                std::string dir(exePath.c_str());
                dir = dir.substr(0, dir.find_last_of('/'));
                const std::string mvk = dir + "/vulkan/lib/libMoltenVK.dylib";
                void *mvkLib = dlopen(mvk.c_str(), RTLD_NOW | RTLD_LOCAL);
                if (mvkLib == nullptr) {
                    fprintf(stderr, "MoltenVK: dlopen %s failed: %s\n", mvk.c_str(), dlerror());
                } else {
                    auto getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(mvkLib, "vkGetInstanceProcAddr"));
                    if (getInstanceProcAddr != nullptr) {
                        volkInitializeCustom(getInstanceProcAddr);
                        res = VK_SUCCESS;
                    } else {
                        fprintf(stderr, "MoltenVK: no vkGetInstanceProcAddr in %s\n", mvk.c_str());
                    }
                }
            }
        }
#else
        VkResult res = volkInitialize();
#endif
"""
replace_once(pv, old, new, "plume_vulkan: MoltenVK of the bundle on iOS")
prepend(pv, "#if defined(__APPLE__)\n#include <TargetConditionals.h>\n#include <dlfcn.h>\n#include <mach-o/dyld.h>\n#include <cstdio>\n#include <string>\n#endif\n",
        "plume_vulkan: includes")

# ---- a disc image iOS cannot map (2026-12-27) ------------------------------------------------
# The SDK maps the whole .iso (7 GB) into memory. Some iPhones refuse ("Disc image could not be
# mapped", then a black screen: a player's logs), their address space being too small with the
# game's 4.5 GB already in it. The image is then read from the file, piece by piece.
disc = sdk / "src/filesystem/devices"
disc_h = sdk / "include/rex/filesystem/devices/disc_image_device.h"
replace_once(disc_h, "#include <memory>\n#include <string>\n",
             "#include <cstdint>\n#include <fstream>\n#include <list>\n#include <memory>\n#include <mutex>\n#include <string>\n#include <vector>\n",
             "disc_image_device.h: includes")
replace_once(disc_h, "  uint64_t file_count() const { return file_count_; }\n",
             "  uint64_t file_count() const { return file_count_; }\n"
             "  // For an image that could not be mapped: `size` bytes at `offset` of the file.\n"
             "  bool ReadAt(uint64_t offset, void* buffer, size_t size);\n",
             "disc_image_device.h: ReadAt")
replace_once(disc_h, "    return uint32_t(mmap_->size() / sectors_per_allocation_unit() / bytes_per_sector());\n",
             "    return uint32_t(image_size_ / sectors_per_allocation_unit() / bytes_per_sector());\n",
             "disc_image_device.h: size without a mapping")
replace_once(disc_h, "  DiscInfo disc_info_{};\n",
             "  DiscInfo disc_info_{};\n"
             "  uint64_t image_size_ = 0;\n"
             "  std::ifstream stream_;  // used when mmap_ is null\n"
             "  std::mutex stream_mutex_;\n"
             "  std::list<std::vector<uint8_t>> tables_;  // the directory tables read while parsing\n",
             "disc_image_device.h: members")
replace_once(disc_h, "  Error Verify(ParseState* state);\n",
             "  const uint8_t* Table(ParseState* state, size_t offset, size_t size);\n"
             "  Error Verify(ParseState* state);\n",
             "disc_image_device.h: Table")

disc_c = disc / "disc_image_device.cpp"
replace_once(disc_c, """  if (!mmap_) {
    REXFS_ERROR("Disc image could not be mapped");
    return false;
  }

  ParseState state = {};
  state.ptr = mmap_->data();
  state.size = mmap_->size();
""", """  ParseState state = {};
  if (mmap_) {
    state.ptr = mmap_->data();
    state.size = mmap_->size();
  } else {
    std::error_code ec;
    const auto size = std::filesystem::file_size(host_path_, ec);
    stream_.open(host_path_, std::ios::binary);
    if (ec || !stream_) {
      REXFS_ERROR("Disc image could not be opened");
      return false;
    }
    state.size = static_cast<size_t>(size);
    REXFS_WARN("Disc image could not be mapped: it is read from the file instead");
  }
  image_size_ = state.size;
""", "disc_image_device: no mapping, read the file")
replace_once(disc_c, "  result = ReadAllEntries(&state, state.ptr + state.root_offset);\n",
             "  const uint8_t* root = Table(&state, state.root_offset, state.root_size);\n"
             "  result = root ? ReadAllEntries(&state, root) : Error::kErrorReadError;\n",
             "disc_image_device: root table")
replace_once(disc_c, "  uint8_t* fs_ptr = state->ptr + state->game_offset + (32 * kXESectorSize);\n",
             "  const uint8_t* fs_ptr = Table(state, state->game_offset + (32 * kXESectorSize), 28);\n"
             "  if (!fs_ptr) {\n    return Error::kErrorReadError;\n  }\n",
             "disc_image_device: volume descriptor")
replace_once(disc_c, "  return std::memcmp(state->ptr + offset, \"MICROSOFT*XBOX*MEDIA\", 20) == 0;\n",
             "  const uint8_t* magic = Table(state, offset, 20);\n"
             "  return magic && std::memcmp(magic, \"MICROSOFT*XBOX*MEDIA\", 20) == 0;\n",
             "disc_image_device: magic")
replace_once(disc_c, """      uint8_t* folder_ptr = state->ptr + state->game_offset + (sector * kXESectorSize);
      if (!ReadEntry(state, folder_ptr, 0, entry.get())) {
""", """      const uint8_t* folder_ptr =
          Table(state, state->game_offset + (sector * kXESectorSize), length);
      if (!folder_ptr || !ReadEntry(state, folder_ptr, 0, entry.get())) {
""", "disc_image_device: folder tables")
replace_once(disc_c, "}  // namespace rex::filesystem\n", """bool DiscImageDevice::ReadAt(uint64_t offset, void* buffer, size_t size) {
  std::lock_guard<std::mutex> lock(stream_mutex_);
  stream_.clear();
  stream_.seekg(static_cast<std::streamoff>(offset));
  stream_.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
  return stream_.gcount() == static_cast<std::streamsize>(size);
}

const uint8_t* DiscImageDevice::Table(ParseState* state, size_t offset, size_t size) {
  if (offset > state->size || size > state->size - offset) {
    return nullptr;
  }
  if (state->ptr) {
    return state->ptr + offset;
  }
  tables_.emplace_back(size);
  return ReadAt(offset, tables_.back().data(), size) ? tables_.back().data() : nullptr;
}

}  // namespace rex::filesystem
""", "disc_image_device: ReadAt and Table")

replace_once(sdk / "include/rex/filesystem/devices/disc_image_entry.h",
             "  bool can_map() const override { return true; }\n",
             "  bool can_map() const override { return mmap_ != nullptr; }\n",
             "disc_image_entry.h: no mapping of a file of an unmapped image")

disc_f = disc / "disc_image_file.cpp"
replace_once(disc_f, "#include <rex/filesystem/devices/disc_image_entry.h>\n",
             "#include <rex/filesystem/devices/disc_image_device.h>\n#include <rex/filesystem/devices/disc_image_entry.h>\n",
             "disc_image_file: include")
replace_once(disc_f, "  std::memcpy(buffer.data(), entry_->mmap()->data() + real_offset, real_length);\n",
             "  if (auto* map = entry_->mmap()) {\n"
             "    std::memcpy(buffer.data(), map->data() + real_offset, real_length);\n"
             "  } else if (!static_cast<DiscImageDevice*>(entry_->device())\n"
             "                  ->ReadAt(real_offset, buffer.data(), real_length)) {\n"
             "    return X_STATUS_UNSUCCESSFUL;\n"
             "  }\n",
             "disc_image_file: read from the file")

# ---- the player's own entrance songs (Documents/music): decoded by iOS (AudioToolbox) ----
# The SDK's Xbox music player decodes with Windows' or Android's decoders; here the iPhone's. The decoder is
# a file of its own, so Apple's headers stay away from the SDK's names.
write(sdk / "src/kernel/xam/apps/xmp_decode_apple.cpp", r"""// The iPhone's decoders for the player's own songs (mp3, m4a, aac, wav, flac): 32-bit float, mono or stereo.
#include <AudioToolbox/AudioToolbox.h>

#include <atomic>
#include <cstring>
#include <functional>
#include <vector>

bool WweDecodeApple(const char* path, const std::atomic<bool>& cancel,
                    const std::function<void(int, int)>& on_format,
                    const std::function<void(const std::vector<float>&)>& on_chunk) {
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(path),
                                                         static_cast<CFIndex>(std::strlen(path)), false);
  if (!url)
    return false;
  ExtAudioFileRef file = nullptr;
  const OSStatus opened = ExtAudioFileOpenURL(url, &file);
  CFRelease(url);
  if (opened != noErr || !file)
    return false;
  AudioStreamBasicDescription in{};
  UInt32 size = sizeof(in);
  if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &in) != noErr ||
      in.mChannelsPerFrame == 0 || in.mSampleRate < 1000) {
    ExtAudioFileDispose(file);
    return false;
  }
  const UInt32 channels = in.mChannelsPerFrame >= 2 ? 2 : 1;
  const UInt32 rate = static_cast<UInt32>(in.mSampleRate);
  AudioStreamBasicDescription out{};
  out.mSampleRate = in.mSampleRate;
  out.mFormatID = kAudioFormatLinearPCM;
  out.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
  out.mChannelsPerFrame = channels;
  out.mBitsPerChannel = 32;
  out.mFramesPerPacket = 1;
  out.mBytesPerFrame = 4 * channels;
  out.mBytesPerPacket = 4 * channels;
  if (ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(out), &out) != noErr) {
    ExtAudioFileDispose(file);
    return false;
  }
  on_format(static_cast<int>(channels), static_cast<int>(rate));
  std::vector<float> chunk;
  bool any = false;
  while (!cancel) {
    chunk.resize(static_cast<size_t>(rate) * channels);  // one second
    AudioBufferList list;
    list.mNumberBuffers = 1;
    list.mBuffers[0].mNumberChannels = channels;
    list.mBuffers[0].mDataByteSize = static_cast<UInt32>(chunk.size() * sizeof(float));
    list.mBuffers[0].mData = chunk.data();
    UInt32 frames = rate;
    if (ExtAudioFileRead(file, &frames, &list) != noErr || frames == 0)
      break;
    chunk.resize(static_cast<size_t>(frames) * channels);
    any = true;
    on_chunk(chunk);
  }
  ExtAudioFileDispose(file);
  return any || cancel;
}
""")

kernel = sdk / "src/kernel/CMakeLists.txt"
write(kernel, read(kernel) + """
if(IOS)
  target_sources(rexruntime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/xam/apps/xmp_decode_apple.cpp")
  target_link_libraries(rexruntime PRIVATE "-framework AudioToolbox" "-framework CoreFoundation")
endif()
""")

music = sdk / "src/kernel/xam/apps/xmp_music.cpp"
replace_once(music, "#include <media/NdkMediaFormat.h>\n#endif\n",
             "#include <media/NdkMediaFormat.h>\n#elif REX_PLATFORM_MAC\n#include <functional>\n"
             "bool WweDecodeApple(const char* path, const std::atomic<bool>& cancel,\n"
             "                    const std::function<void(int, int)>& on_format,\n"
             "                    const std::function<void(const std::vector<float>&)>& on_chunk);\n#endif\n",
             "xmp_music: the iPhone decoder's declaration")
replace_once(music, "#if REX_PLATFORM_ANDROID\n  // The phone's decoders: no wma, but ogg.\n",
             "#if REX_PLATFORM_MAC\n  // The iPhone's decoders: no wma, no ogg.\n"
             "  return ext == \".mp3\" || ext == \".m4a\" || ext == \".aac\" || ext == \".wav\" || ext == \".flac\";\n"
             "#elif REX_PLATFORM_ANDROID\n  // The phone's decoders: no wma, but ogg.\n",
             "xmp_music: the iPhone's file types")
replace_once(music, "#if REX_PLATFORM_ANDROID\n    // A whole song decoded ahead",
             "#if REX_PLATFORM_ANDROID || REX_PLATFORM_MAC\n    // A whole song decoded ahead",
             "xmp_music: 20 s ahead on the iPhone too")
replace_once(music, "#if REX_PLATFORM_WIN32 || REX_PLATFORM_ANDROID\n  decoded = Decode(\n      track.path, st.cancel,\n",
             "#if REX_PLATFORM_WIN32 || REX_PLATFORM_ANDROID || REX_PLATFORM_MAC\n"
             "#if REX_PLATFORM_MAC\n  decoded = WweDecodeApple(\n      track.path.c_str(), st.cancel,\n"
             "#else\n  decoded = Decode(\n      track.path, st.cancel,\n#endif\n",
             "xmp_music: decode on the iPhone")
