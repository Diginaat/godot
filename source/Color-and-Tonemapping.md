# Color and Tonemapping

Tonemapping turns the HDR light your scene computes into the picture on your screen. This fork adds two new tonemappers
and a smarter auto exposure. The working color space stays linear Rec.709, so nothing in your project changes unless you choose it.

## The tonemapper list

Set it on `Environment.tonemap_mode`.

| Mode | Origin | Character |
| --- | --- | --- |
| Linear, Reinhard, Filmic, ACES, AgX | Stock Godot | As before |
| **ACES Reference** (value 5) | Fork | The real ACES output transform: film-like, rich contrast |
| **Piecewise** (value 6) | Fork | Hable's 2017 curve with toe and shoulder controls |

The numbers 5 and 6 were appended after AgX, so projects keep their saved tonemapper.

### ACES Reference

The full Academy transform (RRT and ODT for Rec.709, 100 nit, dim surround). Evaluated analytically per pixel, so it costs
about 0.12 ms at 4K. It matches OpenColorIO's reference within 0.0007.

- Middle gray 0.18 shows at 0.104.
- Stock `ACES` multiplies its input by 1.8. Switching from it? Add about +0.85 EV (`tonemap_exposure` 1.8) to match brightness.
- `tonemap_white` has no effect here and is hidden.
- SDR output only.

**Use it for:** a cinematic, game-industry-standard look.

### Piecewise

A curve in three parts: toe (shadows), linear middle, shoulder (highlights). You control it:

| Property | Default | Effect |
| --- | --- | --- |
| `tonemap_toe_strength` | 0.5 | How much the shadows are pulled down (0 none, 1 black) |
| `tonemap_toe_length` | 0.5 | How far the toe reaches up |
| `tonemap_shoulder_strength` | 2 | Extra stops of highlight range squeezed in |
| `tonemap_shoulder_length` | 0.5 | Share of the range the shoulder takes |
| `tonemap_shoulder_angle` | 0 | Softness of the approach to white |

Applied per channel, so very bright saturated colors drift toward the display primaries. ACES Reference and AgX handle hue
differently. Choose by look.

**Use it for:** a custom filmic look with real control over contrast.

Both work in Forward+, Mobile and Compatibility.

## Histogram auto exposure

Stock auto exposure averages every pixel, so one bright lamp or the sun makes the whole image jump dark. The fork adds
**histogram metering** and makes it the default.

How it works: each pixel goes into a brightness bin. The exposure uses the average of the middle part (default 10 % to 90 %) and
ignores the extremes. A small bright light or a deep shadow no longer moves the exposure.

| `CameraAttributes` property | Meaning |
| --- | --- |
| `auto_exposure_metering` | `Histogram` (default) or `Average` (stock) |
| `auto_exposure_low_percent` | Ignore the darkest pixels below this (default 10) |
| `auto_exposure_high_percent` | Ignore the brightest above this (default 90) |
| `auto_exposure_speed` | Speed adapting to brighter scenes |
| `auto_exposure_darker_speed` | Speed adapting to darker scenes |

Adaptation runs in log space, depends on time and not frame rate, and never overshoots. It is faster than the old method
(0.063 ms vs 0.155 ms at 1.95 MP). Forward+ only.

> **Behavior change:** projects with auto exposure on now meter with the histogram, and may look brighter. Set
> `auto_exposure_metering` to **Average** for the old result.

## Tips

- Pick the tonemapper **first**, then set exposure, then tweak lights.
- Compare modes on a gray ball and a skin tone, not only on a sunset.
- If a scene is "washed out" after switching to ACES Reference, raise exposure about +0.85 EV.

See also [[Atmosphere and Sky]] and [[Lighting and Materials]].
