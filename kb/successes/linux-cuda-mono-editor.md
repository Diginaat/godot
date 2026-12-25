---
type: Success
title: Linux .NET editor with CUDA PhysX, Blast, and Flow
description: Built the Linux x86-64 .NET editor and verified the three NVIDIA integrations together from C#.
tags: [build, linux, dotnet, cuda, physx, blast, flow]
status: stable
generated: { by: openai/gpt-6.2-sol, at: 2026-12-21T00:00:00Z }
---

On Fedora 45 x86-64, source revision `5685fa0433` built a Godot 4.8 RC .NET
editor with SCons `-j11`, NVIDIA's `ovphysx-0.5.11` SDK sources, CUDA 13.3,
Clang 21 for PhysX, and .NET 10. The C# glue from that editor produced Debug
and Release API assemblies, editor tools, and a local NuGet feed.

A C# project restored from the local feed and ran on the new editor. Its
headless run reported `PhysX 5.10.0 initialized [GPU]` on an RTX 3060 and
fractured a box with Blast. A separate Vulkan Forward+ run started the Flow
simulation grid and also passed the CUDA and Blast checks. Wayland printed
warnings about missing compositor protocols; neither affected the smoke check.

A project with NuGet source mapping for the fork initially failed with
`MSB4236`: it requested `4.8.0-rc`, but its configured feed offered only
`4.8.0`. Adding the four matching fork packages (SDK, GodotSharp,
GodotSharpEditor, and source generators) to that feed let the project restore
and build with zero warnings and errors. The project and source mapping did
not need changes.

On a host without system development packages, CUDA can be installed from
NVIDIA's redistributable components in a user prefix. Blast and Flow's older
Packman Python builds needed `libcrypt.so.1`. Flow's runtime targets `nvflow`
and `nvflowext` needed X11 headers but did not need the OpenGL development
headers used by NVIDIA's standalone Flow editor. See the [build runbook](
../../CUSTOM_BUILD.md) and [CUDA archive layout note](/mistakes/linux-cuda-redist-library-directory.md).
