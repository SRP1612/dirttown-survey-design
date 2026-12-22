# Native grade lines and vehicle occlusion

Static inspection on 2026-12-17 of Dirt Town 0.2.0, loader game ID
`25c710534b58`, Steam build 27366926. Executable SHA-256
`C8569B9D05F75550D7ADC4EF868E2826FE792BCF194290C20979CA76E01ACF35`.
All code locations are RVAs for this build only. No live rendering test.

## Finding

The game builds world-space line segments, but disables depth testing for the
**grade strings** draw. Reusing its list alone cannot guarantee that a vehicle
will hide our road. Objects drawn later can still cover those lines. The
terrain shading, stick models and cab indicators may use other passes.

## Evidence

1. The frame update calls `0x11756C0` at `0xE41B16`. This clears the segment
   vector at game state + `0x16680/88/90` (begin/end/capacity), checks visibility,
   calls the mesh builder at `0x11759A1` and samples the known design-height
   function `0xCD0910` at `0x1176617`, `0x1176685` and `0x1176824`.
2. At `0xC5DD30` the renderer counts 96-byte records. Buffer creation at
   `0xC5DDD0` references the literal `grade strings`. At `0xC5DE50` it converts
   two double-precision endpoints relative to a shared origin and scales both
   endpoint alphas, packing 64 bytes per instance. The buffer is at renderer
   + `0x8FE0`. The draw at `0xC62C30..0xC62D03` binds pipeline + `0xCF0`,
   that buffer, a view block and a width uniform, then draws six vertices
   per instance. An empty list skips this draw.
3. Shader names `string_vs` and `string_fs` at `0xC502B1` and `0xC502E1`
   flow through stack slots + `0x228/230` to pipeline creation at `0xC51CE2`.
   The result goes via + `0x1B8` to renderer + `0xCF0` at `0xC52BC4`.
   The pipeline descriptor starts at rsp + `0x5F0`. Using the x64
   [SDL GPU layout](https://github.com/libsdl-org/SDL/blob/main/include/SDL3/SDL_gpu.h),
   depth test and write are bytes + `0x82/83`. The game clears writes at
   `0xC51BC9`, clears testing at `0xC51CC2` immediately before creating the
   strings pipeline, then restores both to 1 at `0xC51D00`. Having a depth
   attachment alone does not enable the test.
4. Windows SDK `dxc -dumpbin` on the installed shaders confirms the vertex
   shader reads `stringSegs` with a 64-byte stride. The fragment shader
   passes through colour and alpha and has no scene-depth resource.

## Recommended experiment

First compare the same fixed chase camera with a vehicle crossing a line,
using Ctrl+O off and on, and G on and off. Identify which marking survives
with the mod hidden. Check a buried section separately. A screenshot can
distinguish the markings but cannot establish pipeline state.

For true occlusion, prototype one independent segment in a scene pass with
opaque vehicle depth available. Reuse the string shader interface with a
separate pipeline, scene depth comparison enabled and depth writes disabled.
Verify the depth attachment, comparison direction, render order, and the
case where the native grid is off before routing road geometry there.
The loader SDK's ML_FRAME exposes ImGui, with no scene-pass callback or
depth attachment. A renderer integration is needed. Do not change the shared
pipeline or borrow the game's vector storage. Keep Ctrl+O's existing
through-terrain view available for buried designs. ImGui labels and dots
would still need separate visibility handling.

## Single-segment test build

Run `mod\build.bat probe` from the repository root. This builds
`mod\build\probe\survey_design.dll` separately. The normal build and
`build.bat install` exclude the probe. The existing loader's HookCall API
and the game's loaded shaders suffice. No extra runtime files are needed.

With Dirt Town closed, keep a backup of the installed DLL outside the mods
folder and substitute the probe DLL in the existing Survey Design mod.
Restart for every swap. The hooks remain installed for the process lifetime.
Use a local test site. This is an unverified renderer integration.

1. With live sticks and the world overlay enabled, select a road stake.
   The WORLD row should say `depth test`. This isolates one cyan chord to
   the next stake at their exact mark heights. The last open-road stake
   uses the previous leg. Num- restores the usual overlay. Ctrl+O hides both.
2. Start with the native grade grid off. Choose an exposed line above ground
   that crosses behind an opaque vehicle from the chase camera. Expect the
   middle hidden and both ends visible. Move the camera and repeat in the
   cab. Toggle G and verify native lines still work. A buried stretch should
   disappear. A line exactly on the ground may flicker because there is no
   depth bias.
3. Check modloader.log for `depth probe` entries for hook installation, pipeline
   creation and first draw. F8 logs readiness and cumulative draw submissions.
   If the count increases but the segment is invisible, check the origin,
   depth comparison and pass attachment in a GPU capture. A submitted draw
   alone does not prove visibility. Restore the original DLL after testing.

The prototype intercepts creation at `0xC51CE2` while the shader handles are
valid. It copies the descriptor and changes only the test flag. It gets the
frame origin at `0xC5C06B`, uploads one private 64-byte instance at
`0xC5C089`, and draws immediately before `0xC62D40` in the scene pass.
That call is reachable with zero native strings. Cleanup follows the native
pipeline teardown at `0xC1DB4A`. Unknown builds and failed initialization
keep the normal overlay. Run `mod\tests\run_tests.bat depth_probe_test` to check
selection and the simulated GPU lifecycle without starting the game.
