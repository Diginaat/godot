# OSC-GI

On-surface radiance cache GI (`modules/osc_gi`), after Tatzgern et al.
2024. The module's own docs are in
[modules/osc_gi/docs](../../modules/osc_gi/docs/README.md); this section
holds what the knowledge base needs beside them.

* [OSC-GI overview](/osc-gi/overview.md) - what it is, where it stands, how it fits this renderer
* [World-space fallback next to the surface caches](/osc-gi/world-space-fallback.md) - why a coarse hash grid improves quality where on-surface entries are missing, and the rule that keeps it from leaking
* [Unity Surface Cache GI](/osc-gi/unity-surface-cache-gi.md) - Unity 6.7's surface cache GI as documented, and what OSC-GI takes from it
