# FTexture research roadmap

The [implemented v2 layout](FTexture.md) is authoritative. The following research targets include future versions. Incompatible changes require a version bump.

## What counts as a win

The target is a smaller file and faster time to a usable texture at equal or
better quality **from the same encoded file**. Also track encode cost, decode
cost, peak memory and feature coverage. Keep every loss visible. A single
counterexample defeats a claim of universal superiority. A test suite can
establish a result only for the measured inputs, machines and configurations.

Use two independent scorecards.

1. **Image codec** — single image, same channels, sample precision, color
   interpretation and metadata. Measure complete bytes, encode time, decode to
   the same preallocated pixel layout, peak working memory and energy where
   supported. No GPU or precomputed mip advantage here.
2. **Engine delivery** — identical requested mip levels, regions, final GPU
   format, sampler behavior and visual quality. Measure package bytes, installed
   bytes including caches, bytes read, request to first usable mip, request to
   full GPU completion, CPU time, render-thread stalls, staging peak and VRAM.
   Include transcoding, mip generation and upload on either side when required.
   Allow both sides prebuilt mip chains and caches and charge for them.

For each scorecard report per-image ratios FTEX / JXL, per-class geometric
means, worst cases, total bytes and simultaneous win rate. No weighted score.
Provisional engineering gate for each class on each target device: at least
10% smaller and 20% faster geometric means for size and full decode or load,
with at least 90% simultaneous wins. Require no quality failures. Report any
regression in encode time, memory, tail latency or feature coverage separately.
Reserve “wins on every metric” for strict wins on every cost with equal or
better fidelity and full coverage. Ties and missing results do not qualify.

## Format boundaries

- Keep the FTEX magic and version byte. Reject unsupported
  versions. A newer asset cannot require a legacy reader to reinterpret its bytes.
- One source asset produces independently selectable builds. **Portable**
  decodes to CPU pixels. **Native** stores platform-specific GPU blocks, with
  BC or ASTC as candidates. Select by actual device support during cooking and
  loading. Provide a portable build for unsupported targets. Count every variant
  shipped together. GPU block compression is lossy relative to original pixels
  unless exact reconstruction is verified.
- Compact single-image layout for small assets. Omit the directory when one
  payload suffices. Indexed layout for streaming. Little-endian header carries
  flags, dimensions, sample layout, transfer function, alpha association,
  semantic usage, mip count and directory location. Include required color
  profiles explicitly. Use checked 64-bit file offsets and lengths.
- Group directory entries by mip, coarse to fine. Each gives a logical tile
  coordinate, codec, byte range, decoded length and checksum. Derive edge
  extents from mip dimensions. Pack small mips together. Store tile-local
  predictors and tables so random access needs no preceding tile. Exact duplicate
  tiles may reference the same payload range with identical descriptors.
  No reference chains. Test whole mip, 64, 128 and 256 pixel tiles, including
  index and alignment overhead. Keep the winner per asset.
- Validate dimensions, mip counts, tile coverage, ranges, overlap, decoded
  sizes and allocation limits before scheduling. Reject unknown required fields,
  invalid checksums and truncated streams. Never publish incomplete mip levels.
  Bound scratch memory and concurrent reads. Test malformed inputs and fuzz
  the standalone reader before loading untrusted assets.

## Encoding decisions

1. Preserve the source and its usage declaration. Separate color, normal,
   scalar mask, packed material channels and HDR. Generate color mips in
   linear light with alpha-aware filtering. Renormalize normal vectors.
   Preserve alpha-test coverage when requested. Keep generated mips out of
   the single-image comparison.
2. Establish a lossless RGBA8 baseline. Always try raw and exact repeats,
   including clipped periods. Try palette indices with bit packing and runs
   for sparse content. For continuous tones compare reversible channel
   differences, left/top/gradient prediction, signed residual mapping and
   contextual entropy coding. Measure fast byte compression and rANS as
   alternatives. Charge for tables and mode signaling. Verify decoded bytes
   including RGB beneath zero alpha before accepting a candidate.
3. Add lossy candidates only after lossless validation. Compare transform
   residuals with quantization against GPU blocks at matched rendered quality.
   Keep a lossless fallback for text, IDs and critical masks. Do not silently
   change channel precision, alpha or color space.
4. Discard candidates that violate quality, memory or target support. Keep
   candidates for which no other candidate improves one cost without worsening
   another. Choose the smallest meeting the target load budget. If none fits,
   report a budget miss and retain the fastest valid candidate. Recheck the
   assembled file on hardware. Record cooking time including candidate search.
   Treat v2 as a separate baseline to catch tiny-image header regressions.

## Loading contract

Keep parsing and CPU reconstruction independent of graphics APIs in FlintCore.
The I/O layer reads the header and required directory ranges, then coalesces
adjacent requests. The renderer supplies format support, row pitch, staging
alignment and a memory budget. Decode directly into caller-owned staging rows
where possible. Native payloads skip pixel reconstruction but still require
transfer and synchronization. Expose a mip only after its GPU fence completes.
Cancel stale reads and release staging storage after the last dependent fence.
Integrate one backend first, then repeat tests on each supported backend.

## Reproducible evaluation

- Freeze a manifest with source hashes, usage, licensing, splits and sizes.
  Include UI and fonts, pixel art, repeating patterns, photos, rendered scenes,
  base color, normal maps, masks, HDR, gradients, noise, odd dimensions and
  transparent edges. Include the four repository PNGs as smoke tests. Aim for
  at least 30 independent held-out assets per class. Keep crops and derivatives
  of a source in one split. Tune on development data only.
- Pin a release of [libjxl](https://github.com/libjxl/libjxl), compiler,
  optimization, CPU features, thread counts, OS, storage and GPU driver.
  Use native harnesses for both. Sweep encoder effort and decoding-speed
  settings, publish commands and retain the size/speed frontier. Compare at
  matched encode budgets and separately against the smallest and fastest
  qualifying JXL files. Mark incomparable points explicitly.
- Lossless requires exact sample and metadata round trips. For lossy tests
  compare quality at equal bytes and bytes at equal quality over several
  operating points. Use the [libjxl benchmark tools](https://github.com/libjxl/libjxl/blob/main/doc/benchmarking.md)
  for perceptual metrics such as Butteraugli on color images. Check alpha
  composites over light and dark backgrounds, angular error for normals,
  per-channel error and threshold flips for masks, and rendered comparisons
  across lighting and mip transitions. Define tolerances per usage before
  opening the held-out set. Include blinded visual review.
- Run single-thread and fixed worker-pool tests. Warm up, interleave formats
  in randomized order and collect at least 50 timed trials per condition.
  Report median, p95 and confidence intervals. Flag inconclusive differences.
  Separate warm memory, warm filesystem and verified cold storage. Label
  unavailable cold-cache measurements. Include progressive JXL decoding for
  first-visible comparisons at matched resolution and quality.

## Milestones and stop conditions

1. Build the native comparison harness and corpus manifest. Reproduce v2
   strengths and losses before attributing speedups to new codecs.
2. Prototype portable lossless modes and measure per-class failures. Drop
   modes whose gains disappear after header or decode costs. Freeze the
   portable subset only after independent round-trip and corruption tests.
3. Compare indexed streaming and native builds on Windows and mobile hardware.
   Keep GPU delivery claims separate from image codec results.
4. Add lossy coding, high bit depth, wide gamut and HDR. Track animation,
   layers, extra channels, progressive display and exact JPEG reconstruction
   against the [JPEG XL feature set](https://jpeg.org/jpegxl/). Mark missing
   capabilities as gaps. Require separate conformance tests for each.

When a class fails, publish the failing examples and investigate the dominant
cost before adding another mode. Keep experimental versions out of shipped
assets until their reader, writer and compatibility tests agree.
