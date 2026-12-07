---
type: Mistake
title: An incremental build kept the old engine name
description: Rebuilding the Windows executable resources updated the file metadata while C++ code still used the old generated name.
tags: [mistake, build, windows]
status: stable
generated: { by: opencode/gpt-6.2-sol, at: 2026-12-07T00:00:00Z }
---

The initial incremental build regenerated `core/version_generated.gen.h`
and the Windows executable resources. Explorer showed the new name, but the
startup banner still showed the former fork name. A SCons dependency rescan alone
still reported the build up to date.

After changing generated branding, check the startup banner as well as file
metadata. If SCons keeps stale objects, invalidate the generated objects
that consume the name and rebuild before packaging.
