---
id: 0046
title: Recording or capturing frames leaks GPU memory
status: resolved
symptom: a harness run's VRAM grows about 3.9 MiB per recorded present (5 GB seen on the Ally)
tags: core,memory
created: 2026-12-08
updated: 2026-12-08
---

Found 2026-12-08 by the interpolation lane after another session saw one OoT3D harness run on the
Ally holding about 5 GB of GPU memory (drm fdinfo), enough to OOM the Ally.

## Observed vs expected

Seven OoT3D scenes without recording held flat at 865 MiB VRAM and 565 MiB GTT, interpolation on
or off. Recording 720 presents grew VRAM from 864 to 3681 MiB, the same with interpolation on and
off. Expected: flat.

## Cause

`RendererVulkan::TryRenderScreenshotWithHostMemory` (the core fork,
`src/video_core/renderer_vulkan/renderer_vulkan.cpp`) destroyed its frame's framebuffer and view
but never the frame image, which the staging-copy path does free. Every capture through the
host-memory path leaked one frame image. `TitlePicker::step` captures through the same call, so
players were hit on the title picker too where the driver takes that path.

## Resolution

Fork 9b6085650 adds the `vmaDestroyImage`; `AZAHAR_REVISION` moves to it.
