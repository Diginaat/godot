---
type: Finding
title: The Low quality preset flickers about 2.7x more than the others
description: Static interior at 1080p - 64 rays per probe (48 blended) flickered 2.7x more than Medium to Ultra and converged 8% too dark. Fixed by spending the same rays as 128 x 512; the render graph switches change nothing.
tags: [ddgi, flicker, stability, quality, rays-per-probe]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-29T00:00:00Z }
sources:
  - id: rtxgi-header
    title: RTXGI-DDGI SDK, DDGIVolume.h (DDGIVolumeDesc defaults)
    url: https://github.com/NVIDIAGameWorks/RTXGI-DDGI/blob/main/rtxgi-sdk/include/rtxgi/ddgi/DDGIVolume.h
  - id: rotation-pr
    title: ZihanWG/VulkanEngine pull request 88, rotate the probe gather's rays every update (hobby engine measurements)
    url: https://github.com/ZihanWG/VulkanEngine/pull/88
---

# What was seen

Flicker in spots on the DDGI test project's interior view, run from the
editor at the project's default quality (Low). The KB's render graph
flicker ([finding](/ddgi/findings/render-graph-bounce-loss.md)) was
ruled out first: on the same build, `GODOT_RG_FULL_BARRIERS=1` and the
editor's debugger (`--remote-debug`) changed nothing (2 runs each).

# Measurement

`dev-renderer-next` (`647923e4c8`), RTX 5070, Vulkan, `--view=interior
--gi=ddgi --anim=0 --res=1920x1080 --frames=600 --measure=60`, 2 runs per
level:

| Quality | Rays per probe (blended) | flicker_std | flicker_px | mean_linear |
| --- | --- | --- | --- | --- |
| Low | 64 (48) | 0.077, 0.080 | 0.04%, 0.18% | 0.0123 |
| Medium | 128 (96) | 0.029, 0.029 | 0.00% | 0.0124 |
| High | 192 (144) | 0.029, 0.024 | 0.00% | 0.0124-0.0125 |
| Ultra | 256 (192) | 0.027, 0.028 | 0.00% | 0.0125 |

A quarter of the rays (`counts.z = rays / 4`, up to the fixed ray limit)
are fixed rays, used for relocation, classification and change detection
but not blended. At Low that leaves 48 random rays per update. RTXGI's
default is 256 rays per probe, with 32 fixed.[^rtxgi-header] A hobby engine
measured mean flicker falling 2.5-2.7x from 256 to 768 rotated rays
per probe.[^rotation-pr]

The `flicker_px` threshold (pixels over 2 levels) hides it: all Low runs
stay under 1%, while the eye sees the spots. `flicker_std` is the number
to watch for this.

# Same ray budget, fewer probes (2026-11-29)

The Low preset now spends its rays as 128 per probe on 512 probes per
frame, the same 65,536 rays per frame as 64 x 1024. Measured with Custom
quality (`--custom=rays,ppf,6,12`, the path the preset takes), same build
and conditions as above:

| Variant | flicker_std (3 runs) | GI buffer mean, converged | Frames to 90% / 98% after sun x0.5 (2 runs) |
| --- | --- | --- | --- |
| Low, 64 x 1024 | 0.076-0.096 | 12.73 | 233-235 / 270-280 |
| 96 x 704 | 0.049-0.081 | - | 250-255 / 274-276 |
| 128 x 512 | 0.029-0.037 | 13.87 | 253-256 / 279-280 |
| Medium, 128 x 2048 | 0.028-0.031 | 13.81 | - |
| Ultra, 256 x 8192 | - | 14.54 | - |

GI buffer mean: `--debug=1 --res=960x540`, 600 frames, mean of 30.
Cost, room view at 1080p, `--gpu-profile`, 2 runs: `ddgi_ms` 0.409-0.410
(Low) against 0.406-0.407 (128 x 512); the trace takes 0.003 ms more,
the blend 0.012 ms less.

So 128 x 512 is as steady as Medium and converges to Medium's brightness
at Low's cost. 64 rays were also biased dark (8% below Medium). Not
verified why; likely the skewed noise of few rays (most updates miss the
bright patch and read low) meeting the noise-aware blend and the firefly
clamp, which trim the rare high updates. The price is about 20 frames more to reach 90%
of a light change; 98% is the same.

# How to apply

- Low is now 128 x 512 (`RenderDDGI::get_quality()`). Below 128 rays per
  probe, expect flicker and a darker result; spend a smaller budget on
  fewer probes per frame instead of fewer rays.
- `flicker_px` misses this kind of flicker; check `flicker_std`.
- Realtime updates use `realtime_rays_per_probe`, default 64, on up to
  16,384 probes per frame: probably the same flicker and dark bias. Not
  measured yet.
- The [brightness clamp](/ddgi/improvements/stability-research.md)
  (`rendering/global_illumination/ddgi/brightness_clamp`, default 0.10)
  is on at Low and Custom only. Interior at 1080p, `flicker_std` of two
  runs (GI mean unchanged, 0.0124 at 128 x 512):

  | Variant | clamp 0 | clamp 0.10 | clamp 0.05 |
  | --- | --- | --- | --- |
  | old Low, 64 x 1024 | 0.090, 0.085 | 0.063, 0.061 | 0.046, 0.044 |
  | Low, 128 x 512 | 0.032, 0.030 | 0.028, 0.028 | 0.022, 0.022 |

  Medium without the clamp: 0.027. The clamp's effect on response time
  and cost, and the clamp at Medium, are not measured yet.

[^rtxgi-header]: RTXGI-DDGI SDK, DDGIVolume.h
[^rotation-pr]: ZihanWG/VulkanEngine pull request 88
