# OSC-GI render pipeline

**Planned.** The pass list and its order are in
[ARCHITECTURE.md](ARCHITECTURE.md#frame-pipeline-planned). This file
records the synchronization rules once the passes exist.

Rules fixed so far:

- OSC-GI runs in the GI slot after the depth prepass and before the
  opaque pass, where `_ddgi_process()` runs today; its outputs are the
  ambient and reflection buffers the opaque pass already reads.
- Secondary-to-secondary rays read the previous frame's radiance buffer
  (ping-pong by frame parity), so an update never reads a value written
  in the same dispatch.
- Allocation results are read by later passes of the same frame through
  storage buffers and indirect dispatch arguments; no CPU readback.
- Add a timestamp fence after the OSC-GI passes if the render graph
  reorders later work into them (the DDGI lesson,
  kb/ddgi/findings/render-graph-bounce-loss.md).
