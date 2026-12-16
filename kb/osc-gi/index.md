# OSC-GI

* [World-grid layout and producer agreement](/osc-gi/world-grid-layout.md) - four vec4 per cell, total versus indirect irradiance, exact pixel metadata and runtime proof

On-surface radiance cache GI (`modules/osc_gi`), after Tatzgern et al.
2024. The module's own docs are in
[modules/osc_gi/docs](../../modules/osc_gi/docs/README.md); this section
holds what the knowledge base needs beside them.

* [OSC-GI overview](/osc-gi/overview.md) - what it is, where it stands, how it fits this renderer
* [World-space fallback next to the surface caches](/osc-gi/world-space-fallback.md) - why a coarse hash grid improves quality where on-surface entries are missing, and the rule that keeps it from leaking
* [Unity Surface Cache GI](/osc-gi/unity-surface-cache-gi.md) - Unity 6.7's surface cache GI as documented, and what OSC-GI takes from it
* [Compare with the path tracer, with enough diffuse bounces](/osc-gi/pathtracer-reference.md) - the path tracer stopped after 2 diffuse bounces; with 8, OSC-GI matches it in brightness and the raster's direct light is the larger error
* [Glossy reflections from the filtered SH](/osc-gi/glossy-from-filtered-sh.md) - the paper's random entry pick flickered without a temporal filter; the GGX lobe over filtered SH is steady and closer to the path tracer
* [OSC-GI has no software tracing](/osc-gi/software-tracing.md) - grid-only hits lose 0.2 to 6.4 dB against the path tracer; hardware ray queries only
* [Denoising OSC-GI in cache space](/osc-gi/denoising.md) - blue noise is a sampling aid; spots came from entry noise under small bright sources: guided rays, R2 per entry, unbiased history control, change propagation
