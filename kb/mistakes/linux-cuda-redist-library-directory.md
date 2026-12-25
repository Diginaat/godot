---
type: Mistake
title: CUDA redistributable library path on Linux
description: NVCC's compiler identification link failed because the redistributable and NVCC used different library directory names.
tags: [build, linux, cuda, physx]
status: stable
generated: { by: openai/gpt-6.2-sol, at: 2026-12-21T00:00:00Z }
---

The CUDA 13.3 Linux x86-64 component archives place `libcudadevrt.a` and
`libcudart_static.a` in `lib/`. Installing them into a shared user prefix was
enough for `nvcc --version` and a compile-only test, but CMake's CUDA compiler
identification failed to link: NVCC searched `lib64/`.

With `lib64` linked to `lib` inside the CUDA prefix, NVCC linked an `sm_86`
test program with Clang 21 and the program ran successfully on an RTX 3060.
Verify both compilation and linkage before invoking the PhysX SDK generator.
