# Custom Godot 4 build: upstream + NVIDIA DLSS/path tracer + PhysX 5

This repository is a personal Godot 4 engine build that combines three sources
and must be kept up to date with all three. This file is the maintenance runbook
for humans and coding agents.

## Sources

| Remote | URL | Branch | What it provides |
| --- | --- | --- | --- |
| `upstream` | https://github.com/godotengine/godot | `master` | Official Godot 4 engine (the base everything tracks) |
| `nvidia` | https://github.com/NVIDIA-RTX/godot | `nvidia-pt-dlss` | DLSS (Streamline), Ray Reconstruction, path tracer, Aftermath |
| `physx` | https://github.com/uno1982/godot | `feature/physx5-module` | `modules/godot_physx/` (PhysX 5, GPU dynamics, Blast, Flow, water, vehicles) |

Main branch: `godot-diginaat-main` (renamed from `nvidia-dlss-physx` on
2026-12-06; GitHub redirects the old name), the default branch of the public
fork **https://github.com/Diginaat/godot**, pushed via the `origin` remote. Never push to `nvidia` (NVIDIA-RTX).

New work goes on the `dev` branch first (also pushed to the fork as `dev`).
Merge it into `godot-diginaat-main` only after the build and smoke tests pass, so
the published branch always works. After publishing, fast-forward `dev` to
`godot-diginaat-main` and push both:
`git push origin godot-diginaat-main dev`.

New path tracer features are tried on `dev-pt` first (branched from `dev`,
also pushed to the fork). Merge `dev-pt` into `dev` only when the step is
finished: build, smoke tests, and the test scene screenshots checked against
raster (see [PATHTRACER_TESTING.md](PATHTRACER_TESTING.md)). Keep `dev-pt`
current by merging `dev` into it after every sync. Release flow:
`dev-pt` -> `dev` -> `godot-diginaat-main`.

If a remote is missing:

```
git remote add upstream https://github.com/godotengine/godot.git
git remote add physx https://github.com/uno1982/godot.git
git remote add fork https://github.com/Diginaat/godot.git
```

## How the three sources are combined

- **Upstream and NVIDIA are merged as git history.** The NVIDIA branch is a few
  commits on top of upstream master (`NVIDIA: Miscellaneous`, `NVIDIA: Dependencies`,
  `NVIDIA: Pathtracer + DLSS`). Merge `upstream/master` and `nvidia/nvidia-pt-dlss` into
  the working branch.
- **PhysX is vendored as a directory, NOT merged.** The `physx` branch is based on
  `4.7-stable`, not master. Merging it would pull hundreds of 4.7 release backports into
  a master-based tree. Only `modules/godot_physx/` is taken from it. Its commits touch no
  other engine file that matters for PhysX.
- `modules/godot_physx/` carries local changes on top of the vendored copy:
  adaptations to upstream master API changes, the `generator="ninja"` line in
  `misc/physx_presets/vc17win64-godot-gpu.xml`, SCons options for
  `physx_sdk`, `physx_gpu`, `blast_sdk` and `flow_sdk` in `config.py`
  (`get_opts()`, so `custom.py` can set them), and
  `PhysXCloth3D.use_global_wind` (the weather module's world wind). Never
  overwrite the directory wholesale; merge 3-way (see below).

### Sync state log

Update this table after every sync.

| Date | upstream/master | nvidia (NVIDIA) | physx module commit | Merge commit |
| --- | --- | --- | --- | --- |
| 2026-10-07 | `e7b12e7492` | `135dff3887` | `2de7ea521f` (Flow builds pipelines on first use) | `4624c40df5` |
| 2026-10-08 | `e7b12e7492` (no change) | `135dff3887` (no change) | `5681d7519a` (Flow on Linux, MIT license) | on `dev`, see log |
| 2026-10-08 | `65e8d16951` | `135dff3887` (no change) | `5681d7519a` (no change) | `4495b586dd` |
| 2026-10-31 | `95c0fa5fe8` (Godot 4.8-beta) | `135dff3887` (no change) | `97bd583c28` (separate render thread, PXTGI reflections, VS 2026 SDK build) | `7c12c34bed` (on `dev`) |
| 2026-11-07 | `b47a795aa5` | `135dff3887` (kept; NVIDIA force-pushed `49a825dc52`, not taken) | `92da57bda8` (cloth wind, ragdoll drives, vehicle engine drives, water and PXTGI fixes) | `09fbb8dbfa` (on `dev`) |
| 2026-11-16 | `b47a795aa5` (no change) | `135dff3887` (kept; NVIDIA still `49a825dc52`, not taken) | `847b2ca459` (groom hair simulation, optional Alembic import with `alembic_sdk`, Blast fracture in the background, XR lens effects, PXTGI fixes, editor icons) | `ed6cd4a3e2` (on `dev`) |
| 2026-11-24 | `94fc09c62d` | `135dff3887` (kept; NVIDIA `49a825dc52` half merged on `dev-nvidia`, not taken) | `aaafe7ed42` | `50e5f5c491` (on `dev`) |
| 2026-12-05 | `5ba7e0ac41` | `135dff3887` (kept; NVIDIA still `49a825dc52`, not taken) | `aaafe7ed42` (no change) | `993242a8e1` (on `dev`) |
| 2026-12-06 | `5ba7e0ac41` (no change) | `135dff3887` (kept; NVIDIA still `49a825dc52`, not taken) | `038f5948c6` (PhysXSkyAtmosphere3D sky with clouds, PXTGI full-float histories, Flow point emitters, Android arm64, area and sleep fixes); adapted to this fork: `PS3DE::BODY_MODE_KINEMATIC`, `Color::operator[]` instead of `components`, `node_3d_editor_viewport.h` include | on `dev`, see log |

### History layout

The history was rebuilt on 2026-10-09 so that each source stays visible
(`git log --first-parent` reads top to bottom as):

| Commits | Source |
| --- | --- |
| Upstream Godot `master` | Official history, never rewritten; joined by merges `Merge upstream Godot master (<sha>)` |
| `NVIDIA: Miscellaneous`, `NVIDIA: Dependencies`, `NVIDIA: Pathtracer + DLSS` | NVIDIA-RTX/godot, original commits and hashes |
| `Merge upstream Godot master (b6a3291ea8) into NVIDIA RTX nvidia-pt-dlss` | Only the conflict resolutions between NVIDIA and upstream |
| `godot_physx: import the PhysX 5 module by Wild Ox Studios` | uno1982/godot `feature/physx5-module` at `2de7ea521f`, verbatim, authored by uno1982 |
| `godot_physx: adapt the module to Godot 4.8 master` | The local module changes |
| Everything after | This fork's own commits, in one line, with upstream merges where they were synced |

Before the rebuild, the first merge (`4f6baae206`) also carried the whole
PhysX module and its adaptations, and four internal merges between `dev`
and the published branch added nothing. Every rebuilt commit has the same
files as the commit it replaces; the old history is in the release tags
(v0.1.0 to v0.5.1 point to it) and in the `backup/history-clean-2026-10-09/*`
branches of the maintainer's machine.

Keep it this way: sync upstream and NVIDIA with merges (step 5 and 6
below), take PhysX module updates as their own commit
(`godot_physx: update to physx module <sha>`), and merge `dev` into the
published branch with `--ff-only` (no merge commit) so the line stays
straight.

## Update procedure

This procedure is called **"sync upstream with diginaat"**. When asked to
do that (or to merge, clone or update from upstream Godot, uno1982's PhysX
fork or NVIDIA), follow the steps below. Upstream is added on top of this
fork; it never replaces it. Every change this fork makes to the engine must
survive the sync and still work afterwards: a sync that loses or breaks one
of them (see "Fork-specific code to preserve" below) has failed, even if it
builds.

1. **Start clean.** `git status` must be empty. Commit or stash first, and save a patch:
   `git diff --binary HEAD > <scratch>/wip.patch`.
2. **Fetch:** `git fetch upstream master; git fetch nvidia; git fetch physx feature/physx5-module`.
3. **See what's new:**
   - `git rev-list --count HEAD..upstream/master`
   - `git rev-list --count HEAD..nvidia/nvidia-pt-dlss`
   - `git log --oneline <last physx commit>..physx/feature/physx5-module -- modules/godot_physx`
4. **Back up:** `git branch backup/pre-sync-<date> HEAD`.
5. **Merge upstream:** `git merge --no-ff upstream/master`.
6. **Merge NVIDIA** if it has new commits: `git merge --no-ff nvidia/nvidia-pt-dlss`.
7. **Update PhysX** if it has new module commits, 3-way, keeping local adaptations:
   ```
   git diff <last physx commit> physx/feature/physx5-module -- modules/godot_physx > physx.patch
   git apply --3way physx.patch
   ```
8. **Build with `-k`** and fix all errors in one pass (see Build).
9. **Smoke test** (see Test). Both must pass before committing.
10. **Commit,** then update the sync state log above.
11. **Publish:** `git push origin godot-diginaat-main`. Before pushing,
    check that no private paths or project names are in tracked files
    (`git grep`); the fork is public.

### Conflict rules (learned the hard way)

- **Never resolve a conflicted file by taking one side wholesale.** The first merge on
  2026-10-07 did that and silently dropped upstream changes in 13 files and fork changes
  in 5. Use `git checkout --conflict=zdiff3 -- <files>` to see the base, and combine
  hunks.
- After any merge, verify the resolutions with
  `git merge-tree --write-tree --name-only HEAD^1 HEAD^2`, which lists the files that
  conflicted.
- **Look for silent duplicates:** when both sides added the same code in different
  places, git auto-merges both copies. This happened with Vulkan `ray_query_features`;
  linking it twice into the `pNext` chain creates a loop.
- **Shader container format:** if `ReflectionData` / `ReflectionBindingData` in
  `servers/rendering/rendering_shader_container.h` changes on either side, bump
  `CONTAINER_VERSION` above both sides' values (currently 5). A stale shader cache with
  the same version but a different layout crashes D3D12 startup (0xC0000005, garbage
  in `ReflectionBindingData` allocation).
- **Fork-specific code to preserve:**
  - `RenderForwardClusteredPT` is the Forward+ renderer, including the fallback in
    `renderer_compositor_rd.cpp`.
  - `SCENE_DATA_FLAGS_USE_DEPTH_FOG` goes after upstream's flags (currently bit 9) in
    both `scene_data_inc.glsl` and `render_scene_data_rd.h`.
  - `ShaderPreprocessor::add_define()` custom defines are applied in `_prepare_state()`.
  - Streamline/Aftermath setup, markers and cleanup in `main/main.cpp`, plus the
    `--gpu-markers`, `--debug-shaders` and `--raytracing-validation` flags.
  - New projects default to the Vulkan driver (`EditorNode::get_initial_settings()`),
    because path tracing needs Vulkan.
  - The project manager warns that a project can break the first time this
    build opens it (`_fork_warning_*` in
    `editor/project_manager/project_manager.cpp`, marker
    `.godot/nvidia_dlss_physx_backup.cfg`). No backup is required.
  - CI `static_checks.yml` runs `prek` via pip instead of the third-party action.
  - The split workspace (`DOCK_SLOT_MAIN_SCREEN_SPLIT`, `EditorMainScreenSplit`,
    `DockSplitWorkspace` in `EditorNode`) and the Live Runtime view
    (`scene/debugger/runtime_state_observer.cpp`,
    `editor/run/live_runtime_plugin.cpp`). See
    [SPLIT_WORKSPACE.md](SPLIT_WORKSPACE.md).
  - Forward+ shader variant feature groups and per-shader skipped variants
    (`SceneShaderForwardClustered::ShaderFeature`, `enable_shader_features()`,
    `ShaderRD::version_set_skipped_variants()`, the mask in
    `ShaderData::set_code()`), and full-key `PipelineHashMapRD`. When
    upstream adds a scene shader variant or changes which passes draw which
    surfaces, give the variant its feature group and keep the skip rules in
    step with the pass routing. See
    [docs/shader-permutations/memory.md](docs/shader-permutations/memory.md).
  - The GPU geometry paths are on by default (`rendering/geometry/gpu_instances/*`,
    `gpu_instance_table`, `multimesh_gpu_culling/*`, `cluster_lod/*`
    streaming and occlusion; `GLOBAL_DEF`s in `render_forward_clustered.cpp`,
    `mesh_storage.cpp` and `rendering_server.cpp`, defaults in
    `ProjectSettings.xml`), except `cluster_lod/enabled`, which is off
    (D041). See D035 and D041 in
    [knowledge/TECHNICAL_DECISIONS.md](knowledge/TECHNICAL_DECISIONS.md).
  - Far directional cascades kept between frames
    (`directional_shadow/far_cascade_update_interval`): the cache in
    `RendererSceneCull::_light_instance_setup_directional_shadow()`,
    `RendererSceneRender::directional_shadow_cache_generation()`, and
    directional shadow passes that clear only their own atlas region in
    Forward+ and Mobile (no whole-atlas clear). See
    [kb/project/directional-cascade-cache.md](kb/project/directional-cascade-cache.md).
  - Forward+ material parameter tables (D036 in
    [knowledge/TECHNICAL_DECISIONS.md](knowledge/TECHNICAL_DECISIONS.md)):
    `MaterialUniforms` as a storage-buffer struct array in
    `scene_forward_clustered.glsl`, `SceneShaderForwardClustered::MaterialTable`
    and its `MaterialData::update_parameters()`, the group id in the sort
    key, the slot in `compressed_aabb_position_pad.w`. Upstream changes to
    the material UBO path must be ported there.
  - Shadow passes multiply the mesh LOD threshold
    (`mesh_lod/lod_change/shadow_threshold_scale`, in `_render_shadow_append()`
    of Forward+ and Mobile). See
    [kb/project/shadow-lod-scale.md](kb/project/shadow-lod-scale.md).
  - Thread-safe `RID_Alloc::owns()` in `core/templates/rid_owner.h` is
    lock-free on x86-64 (D012 in
    [docs/core-modernization/decisions.md](docs/core-modernization/decisions.md)),
    with the release store of `max_alloc` in `_allocate_rid()`. Upstream
    reverted its own version (godotengine/godot#114900); if upstream lands
    a fixed lock-free `owns()`, take theirs and drop this.
  - `HashSet` (`core/templates/hash_set.h`) allocates one block per table
    (`_allocate_block()`, `_free_block()`; D013). Upstream changes to its
    allocation, resize or copy code must be ported to the block layout.
  - `DynamicBVH::Volume` (`core/math/dynamic_bvh.h`) has an SSE layout and
    kernels on x86-64 single precision (`DYNAMIC_BVH_SSE`; D014). Upstream
    changes to `Volume` must be made in both the SSE and the scalar code.
  - `RenderingServerDefault::finish()` makes the main RenderingDevice
    current on the main thread again after the separate render thread
    ends, so its `finalize()` runs at exit (without it the guard skipped
    the shutdown and objects leaked). Drop it if upstream fixes the same.
  - The level streaming module (`modules/level_streaming/`:
    `LevelStreamer3D`, `LevelStreamCell3D`) and its export hook,
    `EditorExportPlugin::get_runtime_dependencies()`, called from
    `_export_find_dependencies()` in `editor_export_platform.cpp` so
    exports of selected scenes include the cells' scenes. If upstream
    changes how exports gather dependencies, keep the hook in the new
    code. See [docs/level-streaming.md](docs/level-streaming.md).
  - The timestamp fence after DDGI (`capture_timestamp("After DDGI")` at the
    end of `RenderForwardClusteredPT::_ddgi_process()`): without it the
    render graph reorders later work into DDGI and the probes flicker in
    spots. See
    [kb/ddgi/findings/render-graph-bounce-loss.md](kb/ddgi/findings/render-graph-bounce-loss.md).
  - Cluster LOD in shadow passes (`_mesh_clod_shadow_append()`,
    `_mesh_clod_shadow_dispatch()` in `mesh_clod.cpp`, called from
    `_render_shadow_append()`, `_render_shadow_process()` and
    `_render_shadow_end()`), and `RenderingDevice::draw_list_draw_indirect_count()`.
    If upstream restructures the shadow passes, keep the three calls.
    See [kb/project/shadow-clod.md](kb/project/shadow-clod.md).
  - Attachment VRS on D3D12 (`drivers/d3d12/rendering_device_driver_d3d12.cpp`):
    the shading rate attachment recognized in `_framebuffer_create()`
    (kept in the attachment list), `RSSetShadingRateImage()` in
    `command_begin_render_pass()`, and `max_texel_size = min_texel_size`.
    Upstream has the bugs these fix; take upstream's fix if it lands.
    See [kb/project/d3d12-vrs-attachment.md](kb/project/d3d12-vrs-attachment.md).
  - Receiver culling of directional shadow casters
    (`rendering/lights_and_shadows/directional_shadow/receiver_culling`):
    `RenderShadowData::camera_receiver_near/far` set by
    `RendererSceneCull` for cascades rendered this frame only,
    `shadow_receivers.glsl` built in `_gpu_instances_shadow_flush()` from
    the depth recorded by `_build_hzb()`, and the test in
    `gpu_instance_cull.glsl` (`MODE_SHADOW_BATCH`). If upstream changes
    how cascades are set up or culled, keep the receiver range. See
    [kb/project/shadow-receiver-culling.md](kb/project/shadow-receiver-culling.md).
  - Instanced cluster element draws in `ClusterBuilderRD::bake_cluster()`
    (`_element_shape()`) and the helper-lane merge by cluster and element
    in `cluster_render.glsl`. Without the shader change, instancing loses
    light bits. Also `Light::linear_color` and
    `LightStorage::_sort_lights_by_depth()`. See
    [kb/project/light-fill-cpu.md](kb/project/light-fill-cpu.md).
  - In the Forward+ ubershader, `scene_instance_load()` (the drawn instance
    loaded once per stage; `SCENE_INSTANCE()` reads that copy) and
    `sc_ddgi_probe_capture()` as pipeline constant 1
    (`pso_ubershader_packed_1`). The C++ side is the ubershader key's
    `ddgi_probe_capture` bit in `_render_list_template()` and
    `GlobalPipelineData::use_ddgi_probe_capture`. If upstream adds
    ubershader pipeline constants, keep constant 1 free or move this one.
    See [kb/project/ubershader-cold-compile.md](kb/project/ubershader-cold-compile.md).
  - The HZB reduction writes four levels per dispatch
    (`mesh_hiz_reduce.glsl` with `LEVELS`, `MeshHiZ::reduce_pipelines[2][4]`,
    the loop in `_build_hzb()`). See
    [kb/project/hzb-fused-reduce.md](kb/project/hzb-fused-reduce.md).
  - `Object::get_native()` and `set_native()` call getters and exactly
    typed setters with `validated_call()` (`_property_accessor_validated()`,
    `_property_value_validated()` in `core/object/object.cpp`). Upstream
    changes there must keep the `call()` fallback. See
    [kb/project/native-property-validated-call.md](kb/project/native-property-validated-call.md).
  - The process loop's prefetch in `SceneTree::_process_group()` (two
    stages: node lines 8 ahead, the script instance and a Node3D's local
    transform 4 ahead, through the address accessors in `Object` and
    `Node3D`), and `GDScriptInstance::notification()` returning before it
    builds the script chain when no script has `_notification()`. See
    [kb/project/process-loop-misses.md](kb/project/process-loop-misses.md).
  - The GPU instance path's instance data built in the scene shader (OD10
    in [docs/optimization/DECISIONS.md](docs/optimization/DECISIONS.md)):
    `gpu_instance_data()` and `scene_instance_load()` in
    `scene_forward_clustered_inc.glsl` (bindings 47 and 49 to 51), the
    calls in every pipeline, `GPUInstanceBindings`, and the scenario's
    `view_buffer`. If upstream adds an `InstanceData` field, set it in
    `gpu_instance_data()` too. See
    [kb/project/gpu-instance-data-in-shader.md](kb/project/gpu-instance-data-in-shader.md).
    The previous transform is not in the table record (OD12):
    `GPUInstancePrevTable`, the entry in `gpu_flags` from bit 8, binding
    52, and the compaction in `_update_gpu_instance_table()`. No lightmap
    UV scale in the record either (OD13): if the GPU path takes
    lightmapped instances, it must come back. See
    [kb/project/prev-transform-table.md](kb/project/prev-transform-table.md).
  - Memory given back after a large scene is unloaded (OD9 in
    [docs/optimization/DECISIONS.md](docs/optimization/DECISIONS.md)):
    lowest-first `GPUInstanceSlots` with `get_capacity()` as the highest
    slot in use, `gpu_buffer_fits()` in `gpu_buffer_capacity.h`, the
    shrink in `SceneState::grow_instance_buffer()`,
    `RenderingDevice::_trim_staging_blocks()` and
    `_trim_transfer_workers()` (upstream code; drop them if upstream
    frees staging memory itself). See
    [kb/project/vram-shrink-after-unload.md](kb/project/vram-shrink-after-unload.md).
  - The OSC-GI module (`modules/osc_gi/`, in development) and its
    `rendering/global_illumination/osc_gi/*` entries in
    `doc/classes/ProjectSettings.xml`. Its renderer hook:
    `RenderGIProviderRD` (`servers/rendering/renderer_rd/render_gi_provider_rd.*`),
    asked in `RenderForwardClustered::_render_scene()` before DDGI
    (`using_gi_provider`, `gi_provider_active_this_frame`, wherever
    `using_ddgi` asks for GI buffers), and `Environment.osc_gi_enabled`
    through `RenderingServer::environment_set_osc_gi_enabled()` down to
    `RendererEnvironmentStorage`. Also `RenderGeometryInstanceBase::serial`
    (never reused), `RenderRaytracing::geometry_sources` (pushed next to
    every `geometry_data` entry), `_gi_provider_build_raytracing()` in
    `RenderForwardClusteredPT`, and the `free_resources()` call in
    `~RenderForwardClustered()`, and `environment_get_osc_gi_enabled()` in
    `cull.rt_enabled` (`renderer_scene_cull.cpp`), and
    `RenderGIRaytracingSceneRD::material_textures` from
    `BindlessBlock::get_textures()` and `get_version()` (OSC-GI makes its
    own compute set of the path tracer's material textures),
    `RenderRaytracing::non_opaque_instance_count` and
    `RT_GEOM_FLAG_ALPHA_TESTED` (128). The path tracer's
    `rendering/pathtracing/max_diffuse_bounces` (`RT_PARAM_MAX_DIFFUSE_BOUNCES`,
    slot 10) is fork-specific too. If upstream restructures the GI slot,
    keep the provider call next to DDGI's. See
    [modules/osc_gi/AGENTS.md](modules/osc_gi/AGENTS.md).
  - The Node3D transform table (`scene/3d/node_3d_transform_table.h`,
    D4 in [kb/project/data-driven-core-plan.md](kb/project/data-driven-core-plan.md)):
    Node3D's local and global transforms, dirty bits, epoch, `top_level`
    and `disable_scale` are in `data.xform` (the node's table row);
    propagation is `_propagate_transform_rows()` and the global
    evaluation `_evaluate_global_row()`. Upstream changes to those
    Node3D fields or to its transform propagation must be made on the
    row, and new notify conditions must update `_update_transform_notify_flag()`.
    CanvasItem has the same table (`scene/main/canvas_item_transform_table.h`):
    its global transform, invalid flag and `top_level` are in `xform`, and
    Node2D's local transform is `_row_local_transform()`. Rows are linked
    to the parent's row only inside the tree; outside it
    `get_global_transform()` composes from the parent items
    (`_get_global_transform_outside_tree()`, upstream tests GH-79453 and
    GH-86841).
  - Transform rows live as long as their node (taken in the Node3D and
    CanvasItem constructors); a move with many child rows propagates on
    `WorkerThreadPool` (`_propagate_transform_rows_parallel()`, D5).
    Render links (D6): `VisualInstance3D::_update_transform_render_link()`
    lists the exact classes whose transform notification only moves the
    render instance; a class added there must not handle
    `NOTIFICATION_TRANSFORM_CHANGED`. Their rows are queued in
    `SceneTree::xform_render_rows` and prepared by
    `SceneTree::_flush_render_links()`. Global evaluation on group
    processing threads goes through `_evaluate_global_row_concurrent()`
    (one writer per row); upstream changes to `get_global_transform()` or
    the dirty bits must keep it.
  - Batched BVH refit (`core/math/dynamic_bvh.*`: `refit_leaf()`,
    `refit_end()`, `Node::refit_pass`). `RendererSceneCull::_update_instance()`
    refits the geometry tree instead of `update()`, finishes it before a
    pair query on it and at the end of `update_dirty_instances()`. Nothing
    may query the geometry tree in between; upstream code that queries it
    from inside the dirty instance loop must call `refit_end()` first.
  - Parallel dirty instance update (`RendererSceneCull::_update_dirty_instances_parallel()`,
    `_update_moved_instance_concurrent()`, `Instance::update_queued` in
    place of the `update_item` list). It mirrors `_update_instance()` for a
    moved mesh or multimesh: upstream changes to that path (new per-instance
    writes, new shared state) must go into the concurrent copy too, or make
    it return `MOVED_SERIAL` for the affected case. Renderers opt in with
    `RendererSceneRender::geometry_instances_begin_concurrent_transforms()`
    and `RenderGeometryInstance::set_transform_concurrent()` (Forward+ only);
    upstream changes to Forward+ `set_transform()` must be repeated there.
  - The node process table (`scene/main/node_process_table.h`, D4b): Node's
    process flags and priorities are in `data.process_row`, and SceneTree's
    process lists hold rows. Upstream changes to process flags, priorities,
    process modes or `SceneTree::_process_group()` must keep the row's
    resolved mode current (`Node::_update_process_row_mode()`).
  - Threaded Forward+ render lists (`_fill_render_list_run()`,
    `_fill_render_list_instance()`, `_fill_instance_data_run()`,
    `_fill_instance_data_element()` in `render_forward_clustered.cpp`;
    `rendering/limits/forward_renderer/threaded_render_lists` and
    `..._validate`). The per-instance and per-element bodies mirror
    upstream's loop bodies: upstream changes to `_fill_render_list()` or
    `_fill_instance_data()` must be ported into them, with any new shared
    write (counter, flag, buffer slot) moved to the serial merge or scan.
    Run the validation setting after porting. See
    [kb/project/parallel-render-lists.md](kb/project/parallel-render-lists.md).
  - Deferred pipeline waits in `_render_list_template()`
    (`render_forward_clustered.cpp`): a draw with no pipeline ready requests
    its specialized pipeline urgently and the list is replayed after one
    wait. Needs `PipelineHashMapRD::try_get_pipeline()`, the `p_urgent`
    argument of `compile_pipeline()` and the `p_front` argument of
    `WorkerThreadPool::add_template_task()`; setting
    `rendering/shader_compiler/low_priority_ubershaders`. Upstream changes
    to the pipeline loop of `_render_list_template()` must keep "request,
    don't wait" while scanning. See
    [kb/project/deferred-pipeline-waits.md](kb/project/deferred-pipeline-waits.md).
  - The lighting work (docs/rendering): `diffuse_response` and the light
    size path in `light_compute()` (`scene_forward_lights_inc.glsl`), the LTC
    sphere in `area_lights_inc.glsl`, and the Forward+ specialization
    constant `use_light_size` (`ShaderSpecialization::packed_1` bit 11,
    `sc_use_light_size()`, set from `LightStorage::has_sized_lights()`). If
    upstream adds `packed_1` bits, move this one, and port upstream changes
    to `light_compute()` into both size paths. See
    [docs/rendering/LIGHTING_ARCHITECTURE.md](docs/rendering/LIGHTING_ARCHITECTURE.md).
  - The ACES Reference tonemapper: `ENV_TONE_MAPPER_ACES_REFERENCE` /
    `Environment.TONE_MAPPER_ACES_REFERENCE` (value 5, appended after AgX),
    `tonemap_aces_reference_inc.glsl` included by `tonemap.glsl`,
    `tonemap_mobile.glsl` (specialization constant 18,
    `TONEMAP_MOBILE_FLAG_TONEMAPPER_ACES_REFERENCE`, with
    `TONEMAP_MOBILE_ADRENO_BUG` after it; it must stay last, now bit 20) and the
    GLES3 `tonemap_inc.glsl`, plus its white in `environment_get_white()`.
    If upstream adds a tonemapper, upstream's value wins (stock projects
    save the number): move this one after it, in the enum, the bindings,
    the shaders' `TONEMAPPER_ACES_REFERENCE` defines and the class
    reference, and keep the Mobile flags in order. See
    [docs/rendering/COLOR_SCIENCE.md](docs/rendering/COLOR_SCIENCE.md).
  - Auto exposure histogram metering: `effects/luminance_histogram.glsl`,
    `Luminance::luminance_histogram_metering()` and the `histogram`
    storage buffer in `LuminanceBuffers`, the metering branch at the
    `luminance_reduction()` call in `renderer_scene_render_rd.cpp` (gated on
    `can_use_storage`), `RS::camera_attributes_set_auto_exposure_metering`
    with enum `CameraAttributesAutoExposureMetering`, the storage's
    `AutoExposureMetering`, and `CameraAttributes.auto_exposure_metering`,
    `_low_percent`, `_high_percent`, `_darker_speed` (default metering
    Histogram). Keep the stock average path intact as the Average mode; if
    upstream changes `luminance_reduction()` or its call, port the change
    to that path and keep the histogram path writing the same 1×1 texture.
    See [docs/rendering/COLOR_SCIENCE.md](docs/rendering/COLOR_SCIENCE.md).
  - The Piecewise tonemapper (Hable 2017): `ENV_TONE_MAPPER_PIECEWISE` /
    `Environment.TONE_MAPPER_PIECEWISE` (value 6, after ACES Reference),
    the five `tonemap_toe_*` / `tonemap_shoulder_*` Environment properties
    and `RS::environment_set_tonemap_piecewise`, the curve solve
    `_tonemap_piecewise_curve()` in `environment_storage.cpp`, and
    `tonemap_piecewise_inc.glsl` included by `tonemap.glsl`,
    `tonemap_mobile.glsl` (spec constant 19, flag `1 << 19`; the Adreno
    flag moved to `1 << 20`) and the GLES3 `tonemap_inc.glsl`.
    `TonemapParameters` holds eight floats, sent as `tonemapper_params`
    plus `tonemapper_params2`: the Forward+ tonemap push constant is 128
    bytes, the guaranteed limit. If upstream adds a field there, move the
    curve into a uniform buffer rather than drop it; if upstream adds a
    tonemapper, renumber ours after it in every place listed. See
    [docs/rendering/COLOR_SCIENCE.md](docs/rendering/COLOR_SCIENCE.md#piecewise-tonemapper-implemented).
  - Physically based atmosphere (Hillaire 2020): the twelve
    `Environment.atmosphere_*` properties and
    `RS::environment_set_atmosphere` (pass-throughs in `rendering_server.h`,
    `rendering_server_default.h`, `rendering_method.h`,
    `renderer_scene_cull.h`, `renderer_scene_render.h/.cpp`),
    `AtmosphereSettings` with the CPU `transmittance()` in
    `environment_storage.h/.cpp`; the `Atmosphere` tables and
    `update_atmosphere()` in `sky.h/.cpp` (called from both
    `render_forward_clustered.cpp` and `render_forward_mobile.cpp` before the
    sky is set up) with `atmosphere.glsl`, `atmosphere_data_inc.glsl`,
    `atmosphere_inc.glsl`; the sky shader's set 0 bindings 16-18
    (`ATMOSPHERE_BINDING_FIRST_INDEX`) and composite after the brightness
    multiply in `sky.glsl`; Forward+ render-pass bindings 53/54 (aerial
    perspective, both in the normal and the SDFGI uniform set) with
    `atmosphere_aerial_perspective_process()` in
    `scene_forward_clustered_inc.glsl` and the per-channel fog
    transmittance (`fog_t_gb`) in `scene_forward_clustered.glsl`;
    `SCENE_DATA_FLAGS_USE_ATMOSPHERE` (`1 << 10`) and
    `atmosphere_inv_ap_distance` (was `pad`) in `scene_data_inc.glsl` and
    `render_scene_data_rd.h/.cpp`; the sun transmittance tint in
    `LightStorage::update_light_buffers()`. If upstream takes binding 53/54
    or flag bit 10, move ours. See
    [docs/rendering/ATMOSPHERE.md](docs/rendering/ATMOSPHERE.md).
  - Contact shadows from omni, spot and area lights (Forward+): the
    positional light list (8 nearest by distance minus range) in
    `RenderForwardClustered::_pre_opaque_render` and its extra layers and
    passes in `_process_sscs`; `RenderDataRD::positional_contact_shadows`;
    `LightInstance::contact_shadow_layer/contact_shadow_pass` with
    `contact_shadows_begin()` and `light_instance_set_contact_shadow_layer()`
    in `light_storage.h`, written to `LightData::sscs_index` (was `pad[0]`, C++
    and `light_data_inc.glsl`) in `update_light_buffers()`;
    `SSEffects::screen_space_contact_shadows()` taking a view-space `Vector4`
    light (w = 0 direction, w = 1 position) and a range, with the clip
    rectangle (`clip_rect` in the push constant and the shader's early exit)
    and the shrunk dispatch; `positional_contact_shadow()` and
    `USE_POSITIONAL_CONTACT_SHADOWS` in `scene_forward_clustered.glsl`, used
    in the omni, spot and area shadow blocks of
    `scene_forward_lights_inc.glsl`; the contact shadow properties no longer
    hidden for non-directional lights in `Light3D::_validate_property`. If
    upstream extends contact shadows to positional lights itself, take theirs
    and keep the clip. See
    [docs/rendering/CONTACT_SHADOWS.md](docs/rendering/CONTACT_SHADOWS.md).
  - Forward+ specular occlusion table: the non-bent-normal branch of
    `SPECULAR_OCCLUSION_DISABLED` in `scene_forward_clustered.glsl` samples
    `specular_occlusion_lut` (`set = 0, binding = 21` in
    `scene_forward_clustered_inc.glsl`), created from
    `servers/rendering/storage/specular_occlusion_lut.h` in
    `_update_render_base_uniform_set()` and freed in the destructor. The
    header is generated by
    `misc/lighting_test_project/tools/make_specular_occlusion_lut.py`.
    If upstream takes binding 21, move ours; if upstream changes the stock
    luminance heuristic, keep the table. See
    [docs/rendering/MATERIAL_RESPONSE.md](docs/rendering/MATERIAL_RESPONSE.md#specular-occlusion).
  - The weather module (`modules/weather/`: wind, `Weather`, profiles, effects),
    the wind in `GrassField3D`'s default material and
    `PhysXCloth3D.use_global_wind`. See [WEATHER.md](WEATHER.md).

## Build (Windows)

A new PC is set up with `devtools\setup\setup_dev_windows.ps1` (see
[devtools/README.md](devtools/README.md)): it checks the tools, installs SCons
and the D3D12 dependencies, sets the remotes, builds the PhysX, Blast and
Flow SDKs once (`modules/godot_physx/misc/build_physx.py --gpu --blast --flow`,
pinned to `ovphysx-0.5.11`, in a `physx-sdk` folder next to the repository)
and writes their paths into `custom.py` (not tracked). SCons reads
`custom.py` on every run, so a build needs no SDK arguments:

```
devtools\build\build.ps1 -KeepGoing
:: or directly
python -m SCons -k platform=windows target=editor production=yes
```

`scons` is not on PATH; use `python -m SCons`. Rebuild the SDKs (delete
`physx-sdk` and run the setup again) only when the module's `build_physx.py`
pin, patches or presets change.

- Output: `bin\godot.windows.editor.x86_64.exe` and `.console.exe`. `PhysXGpu_64.dll`,
  the four `NvBlast*.dll` and `nvflow.dll`/`nvflowext.dll` are copied next to it
  automatically.
- Run SCons from PowerShell or cmd. From Git Bash it can't find the D3D12 and
  AccessKit dependencies and stops at configure.
- Close any running editor from `bin\` first, or the link fails with `Access is denied`.
- Not built yet: .NET/C#
  (`module_mono_enabled=yes` + `modules/mono/build_scripts/build_assemblies.py`).

## Versioning

The editor and project manager display the upstream engine name, `Godot Engine`,
from `version.py`.

This build has its own version, separate from Godot's. It lives in
`CUSTOM_VERSION` at the repository root (`MAJOR.MINOR.PATCH`). Godot's own
`version.py` is never edited, so upstream merges stay clean.

- **MAJOR:** a change that breaks existing projects or removes a feature of
  this build.
- **MINOR:** a new feature of this build (for example, the in-editor DLSS
  installer), or moving to a new Godot minor version (4.8 to 4.9).
- **PATCH:** fixes, and syncs with upstream, NVIDIA or PhysX that add no
  feature of this build.

Bump `CUSTOM_VERSION` in the commit that prepares a release, not before. A
version number is never reused.

Releases on GitHub name the Godot base and the own version (before 0.9.0 the
name part was `nvidia-rt-dlss-physx`, title "Godot NVIDIA + PhysX"):

| What | Format | Example |
| --- | --- | --- |
| Git tag | `godot<major>.<minor>-<status>-diginaat-physx-v<own>` | `godot4.8-beta-diginaat-physx-v0.9.0` |
| Release title | `Godot fork Diginaat + PhysX (Godot <major>.<minor>-<status>) v<own>` | `Godot fork Diginaat + PhysX (Godot 4.8-beta) v0.9.0` |
| Zip | `godot_<major>.<minor>-diginaat-physx_v<own>-editor_windows_amd64[_mono].zip` | `godot_4.8-diginaat-physx_v0.9.0-editor_windows_amd64.zip` (.NET: `..._amd64_mono.zip`) |
| Export templates | `godot_<major>.<minor>-diginaat-physx_v<own>-export_templates_windows_amd64[_mono].tpz` | `godot_4.8-diginaat-physx_v0.9.0-export_templates_windows_amd64.tpz` |

`package_editor_win64.ps1` builds the zip name from `CUSTOM_VERSION` and
`version.py`, and prints the tag and title to use.

| Own version | Godot base | Tag | Notes |
| --- | --- | --- | --- |
| 0.1.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.1.0` | First release (originally tagged `v4.8-dev-2026.10.08`) |
| 0.2.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.2.0` | In-editor DLSS installer |
| 0.3.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.3.0` | Blast and Flow in releases; path tracer: volumetric fog, glass |
| 0.4.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.4.0` | DDGI Forward+ global illumination and `DDGIVolume` node |
| 0.5.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.5.0` | DDGI baking, realtime updates, smooth light changes, bounce energy, probe count |
| 0.5.1 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.5.1` | Windows export templates (standard and .NET); exported games get the PhysX, Blast, Flow and DLSS DLLs |
| 0.5.2 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.5.2` | Fixes: exported games with an embedded PCK crashed at startup; viewport jitter when DLSS is selected but not installed |
| 0.5.3 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.5.3` | Same build as 0.5.2; the editor zips no longer put the files in a `.` folder |
| 0.6.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.6.0` | DDGI: dark caves and tunnels (no sky light or sky reflections), DDGI-lit volumetric fog, guided probe rays, faster response to moving objects, up to 30% faster; screen reader support (AccessKit) |
| 0.7.0 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.7.0` | DDGI: near-field rays (bounce light from nearby objects in place, following them), moving objects lit without smears or noise, emissive surfaces as direct lights, low resolution apply (faster), least-squares baking, visible probes updated first |
| 0.7.1 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.7.1` | DDGI: moving objects of any shape (boxes, poles, planks, capsules), not only spheres; fix: ray tracing output binding format in DDGI dispatches |
| 0.7.3 | 4.8-dev | `godot4.8-dev-nvidia-rt-dlss-physx-v0.7.3` | DDGI fixes: no flicker or blotches in dark places, no white dots near bright openings, near-field rays shorter (0.5 spacings); tunnel test view |
| 0.8.0 | 4.8-beta | `godot4.8-beta-nvidia-rt-dlss-physx-v0.8.0` | Godot 4.8-beta base, PhysX module `97bd583c28`; DDGI: near-field rays removed (dark spots that moved with the camera), DDGI rays through glass fixed |
| 0.8.1 | 4.8-beta | `godot4.8-beta-nvidia-rt-dlss-physx-v0.8.1` | Reflections: `PlanarReflector3D` with a mirror pass, automatic reflections from `DDGIVolume`, budgeted DDGI-normalized reflection probes; DDGI adaptive update budget; fix: sky flicker in mirrors with volumetric fog |
| 0.9.0 | 4.8-beta | `godot4.8-beta-diginaat-physx-v0.9.0` | New release names (`diginaat-physx`); Modern Compact editor theme with Atkinson Hyperlegible Next; split workspace and Live Runtime view; large-world geometry (GPU culling, cluster LOD, far-field voxels, HZB occlusion); project backup before first open; Godot master `b47a795aa5`, PhysX module `92da57bda8` |
| 0.9.1 | 4.8-beta | `godot4.8-beta-diginaat-physx-v0.9.1` | Native weather and wind (`modules/weather`: `WindServer`, `WindZone3D`, `Weather` with profiles, sky, rain and wet surfaces, haze, lightning, sound); shadow speed-ups (far directional cascades kept between frames, coarser shadow LODs); no per-field GPU timestamps in `VoxelField3D` and `GrassField3D`; fixes: RenderingDevice shutdown with the render thread, transparent popup corners |
| 0.10.1 | 4.8-beta | `godot4.8-beta-diginaat-physx-v0.10.1` | GPU-driven instances on by default (persistent instance table, GPU culling into indirect draws, shadow casters, HZB occlusion, material parameter tables); scene runtime (groups, children cache, transform propagation, process loop: scene instancing 10.7x and node churn 11.4x at 100k nodes); core containers (lock-free RID ownership checks, one-allocation HashSet, String-key byte hash, SSE DynamicBVH); PhysX module `847b2ca459` (groom hair, Blast background fracture, XR lens effects); new export templates required |
| 0.10.2 | 4.8-beta | `godot4.8-beta-diginaat-physx-v0.10.2` | Fewer shader and pipeline permutations (Forward+): scene shader variants compiled per feature group when the feature is first used, each material skips the variants it can't draw with, no precompiled transparent pipelines that no pass draws, pipeline maps keyed by the whole key; compiled shader bytes and the loaded Vulkan pipeline cache freed after use (120 materials: variants 3,556 to 472, cold stall 146 to 95 s on Vulkan and 239 to 96 s on D3D12, warm 2.4 to 0.65 s, memory 353 to 84 MB); fix: SDFGI pass bindings for GPU instances |
| 0.10.3 | 4.8-beta | `godot4.8-beta-diginaat-physx-v0.10.3` | The project manager no longer forces a backup before this build first opens a project; it warns that the project can break, with "Open Anyway" and "Cancel" |

## Release packages (Windows)

All builds use `production=yes`. With MSVC that means the static CRT and no
debug symbols; LTO stays off on purpose (the platform script says it doesn't
help with MSVC), so an incremental build is quick. The release steps are in
[devtools/README.md](devtools/README.md#release):

```
devtools\build\build.ps1 -Target release      # both editors, all four templates, C# assemblies
devtools\test\smoke.ps1
devtools\test\smoke.ps1 -Mono
powershell -File devtools/package/package_editor_win64.ps1
powershell -File devtools/package/package_editor_win64.ps1 -Mono
```

The zips land in `dist/` (gitignored). The script bundles the editor exes,
`PhysXGpu_64.dll`, the Blast DLLs (`NvBlast.dll`, `NvBlastGlobals.dll`,
`NvBlastExtAuthoring.dll`, `NvBlastExtShaders.dll`), the Flow DLLs
(`nvflow.dll`, `nvflowext.dll`), the D3D12 Agility SDK DLLs, the license
files and, for mono, `bin/GodotSharp/`. Blast and Flow are always included:
the script fails if any of their DLLs is missing from `bin/`. NVIDIA
Streamline DLLs are bundled only with `-WithNvidiaRuntime` (private use; never
`bin/development/`, which holds the debug variants).

### Export templates

Four builds (`devtools\build\build.ps1 -Target templates`, and again with
`-Mono`), packaged as `.tpz` in `dist/` and installed with Editor > Manage
Export Templates > Install from File:

```
powershell -File devtools/package/package_templates_win64.ps1
powershell -File devtools/package/package_templates_win64.ps1 -Mono
```

The `.tpz` holds the templates (release, debug and their console wrappers),
the D3D12 Agility SDK DLLs (`D3D12Core.x86_64.dll`, as the Windows export
expects) and the licenses; `version.txt` comes from the template binary
(`4.8.dev`, `4.8.dev.mono`). PhysX GPU, Blast and Flow DLLs are not in the
templates: `NativeRuntimeExportPlugin`
(`editor/export/native_runtime_export_plugin.cpp`) copies them from the
editor's folder next to every exported Windows game, and the NVIDIA
Streamline / DLSS files too when they are installed there (the editor's
DLSS installer). Export options: `native_runtime/include_physx_libraries`,
`native_runtime/include_nvidia_dlss`. So games made with this editor ship
DLSS, but the public editor and template downloads never contain it.

## Test

`devtools\test\smoke.ps1` (and `-Mono` for the .NET editor) runs all of them
with the console exe. A pass means exit code 0, no `ERROR:` lines, and the
expected log line.

| Check | Command | Expect |
| --- | --- | --- |
| PhysX GPU, D3D12 | `--verbose --disable-vsync --path <godot-physx-example> --quit-after 600` (and again with `--editor`) | `PhysX 5.10.0 initialized [GPU]` |
| Path tracer, Vulkan | The DDGI test project's room with `--pt=1`, `--rendering-driver vulkan` | Noisy path-traced image; no "Raytracing not supported" warning |
| DDGI | The DDGI test project's interior with `--measure` | Renders and measures without errors |

## Known limitations

- **Path tracing is Vulkan only.** The D3D12 driver has no ray tracing implementation
  (all stubs, in upstream too). Projects set to `driver.windows="d3d12"` show a warning
  and render with rasterization.
- Linux x86-64 PhysX GPU, Blast and Flow were verified together in this fork's
  Godot 4.8 RC .NET editor. See the [Linux build and smoke test finding](
  kb/successes/linux-cuda-mono-editor.md).
