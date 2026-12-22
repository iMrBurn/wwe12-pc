// WWE '12: in-between frames (120 / 180 / 240 shown per second in matches), see wwe12_frame_interp.cpp.
#pragma once

#include <rex/types.h>

#include <plume_render_interface.h>

// PC only, Vulkan and DirectX 12 (DirectX 11 has no second list to replay on).
#if defined(SVR_NATIVE_RENDERER) && defined(_WIN32) && !defined(REBLUE_D3D11)
#define WWE12_FRAME_INTERP 1
#endif

namespace bd::gpu {

struct VideoState;
struct GuestTexture;
struct GuestVertexDeclaration;

#if defined(WWE12_FRAME_INTERP)
using InterpPresentPass = void (*)(VideoState &, GuestTexture *, plume::RenderTexture *, plume::RenderFramebuffer *);

// BeginCommandList: the list this frame's commands go to (`real`, or the recorder standing in for it).
plume::RenderCommandList *InterpWrapList(plume::RenderCommandList *real);
// The frame being drawn is recorded (render thread, state().mutex held).
bool InterpRecording();
// Recorded so far onto the real list, no in-between frame this time; the frame goes on as usual.
void InterpFlushPlain(VideoState &s);
// Present of a recorded frame: in-between frames and the frame itself drawn into pictures, submitted, and handed
// to the thread that shows them. False: nothing done, present as usual.
bool InterpPresent(VideoState &s, GuestTexture *rt, InterpPresentPass pass);
// The presenting thread has shown everything and is idle (before the swap chain is used or rebuilt elsewhere).
void InterpDrain();
// End of every Present: this frame's data becomes the previous frame's; decides whether the next one is recorded.
void InterpFrameEnd(VideoState &s, bool shown_by_interp);

// What the renderer uploads and draws (render thread). `cpu` = the bytes the GPU reads.
void InterpNoteVsBlock(u64 gpu_address, plume::RenderBufferReference ref, const u8 *cpu);
void InterpNoteStream(plume::RenderBufferReference ref, const u8 *cpu, u32 size, bool floats);
void InterpNoteDraw(VideoState &s, u32 device_guest, u32 count, u32 start, i32 base_vertex);
// The next frame's data is wanted (the notes above are worth making).
bool InterpActive();

void InterpApplyVsync(VideoState &s);  // gpu/present.cpp
#else
inline bool InterpActive() { return false; }
#endif

}  // namespace bd::gpu
