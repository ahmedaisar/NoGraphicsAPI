# LLM inference development roadmap

## Objective

Develop an inference-oriented compute layer on top of this repository's Vulkan backend, with an initial validation target of Intel Meteor Lake Xe-LPG integrated graphics on Windows 11. The first milestone is not a complete LLM runtime: it is a reliable, measurable proof that the existing GPU-pointer and heap model can execute inference-shaped compute workloads on the target device.

The implementation must preserve the upstream graphics library as a usable library. Inference-specific APIs, kernels, tests, and documentation belong in a separate `inference/` subtree and must not silently change the existing public graphics API.

## Target and non-goals

### Initial target

- Windows x64, MSVC, Vulkan backend.
- Intel Core Ultra 5 135U / Meteor Lake integrated graphics (PCI device ID 0x7D45; Xe-LPG).
- UMA-aware allocation with CPU-visible and GPU-accessible memory.
- GPU-first execution; CPU work is limited to orchestration, tokenization, file I/O, and explicitly selected fallbacks.
- Quantized inference is the primary workload. Initial kernel work should prioritize decode/GEMV, then prefill/GEMM.

### Not in the first milestone

- A production OpenAI-compatible server.
- Full GGUF compatibility or tokenizer coverage.
- Multi-GPU, distributed inference, training, speculative decoding, or a general tensor framework.
- Assuming that unified physical memory means all Vulkan memory types have equal CPU/GPU bandwidth or latency.

## Repository findings that shape the plan

- The current library already exposes compute pipelines, dispatch, GPU heaps, typed GPU pointers, root arguments, barriers, and timeline synchronization. A separate graphics-free backend rewrite is not the first step.
- The Vulkan backend currently has a graphics-oriented fixed device baseline. In particular, `VK_EXT_mesh_shader` is required by device creation even though compute-only inference does not need mesh shaders.
- The Vulkan implementation supports CPU-visible, GPU-only, and readback heaps. CPU-visible upload/descriptor heaps require device-local, host-visible, coherent memory; there is no host-only fallback for those heap classes.
- The existing Windows documentation says Intel Arc B390 is tested and requires the descriptor-buffer path. That is not evidence that Meteor Lake Xe-LPG supports the same extension set or memory behaviour.
- The repository's `AGENTS.md` is authoritative for all changes. In particular, project code avoids the C++ standard library, exceptions, RTTI, and unnecessary abstractions. Do not introduce conflicting conventions in the inference subtree.

## Architecture direction

Keep the inference runtime separate from the low-level GPU API:

1. **Device capability and diagnostics** — report adapter identity, Vulkan API/driver versions, required extensions/features, queue capabilities, memory heaps/types, and selected descriptor path. Do not infer support from GPU family names.
2. **Inference compute layer** — owns compute PSOs, dispatch, root arguments, barriers, and timeline points. It should use the existing NoGraphicsAPI API wherever possible.
3. **UMA memory manager** — owns persistent model-weight allocations, KV-cache allocations, reusable activation/scratch arenas, and upload/readback policy. Allocation classes must be based on queried Vulkan memory properties and measured behaviour.
4. **Tensor/kernel layer** — starts with copy/fill and correctness probes, then quantized GEMV/GEMM, followed by RMSNorm, RoPE, attention, and fused paths.
5. **Model/runtime layer** — later adds GGUF parsing, tokenizer, model graph scheduling, sampling, and an optional server interface. This layer must not leak into the GPU backend.

Do not make the runtime depend on NoGraphicsAPIUtility allocators as a permanent architectural constraint. They may be reused initially, but inference allocation lifetimes and reuse policies should be independently testable.

## Phased PR sequence and acceptance gates

### Phase 0 — repository audit and roadmap (this PR)

- Record the existing compute, memory, synchronization, and build constraints.
- Establish the target hardware assumptions and explicitly unresolved compatibility questions.
- Define PR-sized phases and acceptance gates.

**Exit gate:** roadmap reviewed; no runtime code changed.

### Phase 1 — compute-only device capability probe

- Add a headless compute probe that reports adapter identity, Vulkan API/driver versions, relevant extension/feature support, queue families, memory heaps/types, and selected NoGraphicsAPI device-creation outcome.
- Separate inference-required capabilities from graphics-only requirements. Do not remove mesh-shader requirements from the existing graphics API without a backwards-compatible design.
- Add a narrowly scoped compute-only device creation path only if the current API cannot create a device on a compute-capable target lacking mesh shaders.
- Add Windows CI compile coverage; hardware execution remains a manual target-device test.

**Exit gate:** probe builds and emits structured diagnostics; target-device output confirms whether Xe-LPG can create a compute device. No compatibility claim is accepted from CI alone.

### Phase 2 — UMA memory proof

- Exercise CPU-visible, GPU-only, and readback allocations independently.
- Verify CPU-write → GPU-read and GPU-write → CPU-read ordering with explicit timeline completion and correct barriers.
- Measure allocation limits, alignment, address validity, and transfer/dispatch correctness.
- Record memory properties and timings; do not assume coherent means cache-free or bandwidth-optimal.

**Exit gate:** deterministic memory correctness tests pass on CI where possible and on the target iGPU; measurements are attached to the PR.

### Phase 3 — compute microbenchmarks and tensor layouts

- Add reusable GPU buffer fill/copy and integer/FP16 arithmetic probes.
- Define minimal tensor and quantized-block layouts with CPU reference tests.
- Add timing infrastructure using supported Vulkan timestamp queries and host wall-clock measurements.

**Exit gate:** kernels match CPU references within documented tolerances and produce repeatable timing data.

### Phase 4 — quantized matrix-vector and matrix-matrix kernels

- Implement a small, explicit initial format set (candidate: Q4_0 and Q8_0 after layout review).
- Optimize decode-oriented GEMV first; add prefill-oriented GEMM after correctness is established.
- Benchmark across shapes, batch sizes, and memory placement policies.

**Exit gate:** correctness, throughput, and memory traffic are reported against CPU reference and an agreed baseline. No unsupported performance target is assumed.

### Phase 5 — inference primitives and KV cache

- Add RMSNorm, RoPE, attention, and KV-cache primitives in separately reviewable steps.
- Define cache layout, alignment, capacity accounting, and synchronization rules.
- Validate long-running repeated decode for data hazards and memory stability.

**Exit gate:** primitive-level reference tests and repeatable multi-token decode tests pass.

### Phase 6 — minimal model execution

- Add a deliberately narrow GGUF reader and one small supported model configuration.
- Implement tokenizer and model-layer scheduling only after kernel and memory contracts stabilize.
- Produce prompt-prefill and token-decode benchmarks separately.

**Exit gate:** end-to-end local inference works on the target device with documented model/quantization constraints.

### Phase 7 — optimization and runtime integration

- Profile bottlenecks before adding fusion or specialization.
- Evaluate graph recording/replay, kernel fusion, weight layout, KV-cache layout, and prefill/decode scheduling.
- Add a CLI/API server only after the inference core is stable.

**Exit gate:** each optimization has before/after measurements and does not regress correctness.

## Validation policy

Every PR should include:

- Scope and non-goals.
- Build/test commands and CI results.
- CPU-reference correctness tests for compute kernels.
- Explicitly labelled hardware-only checks.
- Performance numbers only when measured; estimated results must be labelled as estimates.
- A short risk/limitations section.

GitHub-hosted CI can validate Windows compilation, static checks, and CPU-side tests. It cannot establish Xe-LPG extension support, memory placement behaviour, or GPU performance. Those gates require a run on the actual 135U.

## Immediate next step

Phase 1 should begin with a read-only Vulkan capability probe and a test of the existing headless compute path. Only after the 135U result is known should we decide whether the graphics device baseline needs a backward-compatible compute-only creation mode.
