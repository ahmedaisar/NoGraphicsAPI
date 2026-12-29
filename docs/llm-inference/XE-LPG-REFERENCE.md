# Xe-LPG inference reference and validation plan

## Decision

Use [t-nasu-ai/llama.cpp-igpu](https://github.com/t-nasu-ai/llama.cpp-igpu) as the primary performance reference for the first inference kernels. Do not copy its implementation or commit to a NoGraphicsAPI-specific kernel design until the target Core Ultra 5 135U has been benchmarked.

This is a reference-runtime and benchmark track, not a replacement of the NoGraphicsAPI project. Keep the long-term runtime architecture open until the measurements establish whether the best route is to extend NoGraphicsAPI, integrate selected ggml/Vulkan work, or maintain both as separate experiments.

## Why this repository matters

The fork contains explicit Intel Xe-LPG / Meteor Lake Vulkan work, rather than generic Intel GPU tuning. Its [Meteor Lake notes](https://github.com/t-nasu-ai/llama.cpp-igpu/blob/igpu/docs/igpu/meteor-lake.md) describe and measure:

- Xe-LPG-specific integer-dot and MoE kernels, including subgroup-size changes intended to reduce register pressure.
- Dense quantized matmul paths and register-based kernels.
- Flash-attention paths, head-size-specific tuning, and q8 KV-cache experiments.
- A device allocation pool intended to avoid slow later allocations on Meteor Lake.
- Correctness checks against CPU results and backend-op tests for the reported paths.

The fork's [benchmark README](https://github.com/t-nasu-ai/llama.cpp-igpu/blob/igpu/README-igpu.md) reports substantial gains on a Core Ultra 5 135H. Examples include Qwen3-Coder-30B-A3B UD-Q2_K_XL prefill improving from 35.0 to 478.8 tokens/s (13.7x) and decode from 7.8 to 31.4 tokens/s (4.03x), and Qwen3.6-35B-A3B UD-IQ3_S prefill improving from 127.9 to 337.8 tokens/s (2.64x) while decode improves from 17.6 to 19.6 tokens/s (1.11x). These are author-reported results, not predictions for the 135U.

The fork's LICENSE is MIT. Any future code reuse must retain its copyright and license notice, identify the exact source files/commits, and be reviewed for compatibility with this repository's own licensing and coding rules. This phase only links to the source; it copies no code.

## What not to assume

- The published machine is a 135H, not the target 135U. Both are Meteor Lake Xe-LPG, but GPU configuration, power limits, cooling and memory behaviour may differ.
- A large prefill speedup does not imply a similar decode speedup.
- Flash attention is not automatically faster on Xe-LPG. The fork's notes show cases where ordinary matmul attention (`-fa 0`) is faster at longer context.
- UMA does not mean every allocation or access pattern has the same bandwidth. The fork documents a case where allocation order affected later compute-buffer performance.
- Do not port Xe2/Lunar Lake-only paths as if they were Xe-LPG optimisations.

## 135U validation protocol

### 1. Record the test environment

Capture:
- Exact CPU and GPU name/device ID; driver version; Vulkan loader and SDK versions.
- Windows build, power mode, AC/battery state, and ambient/cooling conditions.
- Available system memory before each run.
- Exact repository commit, build configuration, compiler version, model filename, model SHA-256 and quantisation.

Use the same laptop, power mode, model file and benchmark arguments for each comparison. Reboot or allow the machine to return to a stable idle state between test groups. Alternate baseline and candidate runs to reduce thermal/order bias.

### 2. Build comparable runtimes

Build upstream llama.cpp at the upstream baseline identified in the fork's benchmark notes and build the fork at the corresponding fork commit. Record any unavoidable base-commit difference; do not describe this as a perfectly controlled same-commit comparison.

Use the Vulkan backend for both builds and confirm the selected adapter is the Intel iGPU, not a discrete GPU or CPU-only path. Keep compiler, optimisation mode and relevant build options aligned.

### 3. Run a small, repeatable matrix

Start with models/quantisations explicitly represented in the fork's report, if available locally:

| Model / quantisation | Purpose |
|---|---|
| Qwen3.6-35B-A3B UD-IQ3_S | MoE prefill and decode |
| Qwen3-Coder-30B-A3B UD-Q2_K_XL | Stress the large reported MoE gains |
| gpt-oss-20b UD-Q4_K_XL | Different architecture and quantised paths |

For each model:
- Measure prompt processing at 512 tokens and token generation at 128 tokens.
- Repeat at least three alternating baseline/candidate rounds; report medians.
- Test context depths 0, 4K and 16K where memory permits.
- Record flash attention on/off and KV-cache type as separate configurations, not mixed into one headline result.
- Capture peak RAM, failures, output correctness and thermal/power behaviour alongside tokens/s.

Do not download multi-GB models as part of CI. Use model files already available to the operator and record their hashes.

### 4. Results format

For every run, retain raw output and a summary with:

| Field | Required value |
|---|---|
| Runtime | upstream / igpu fork |
| Commit | full SHA |
| GPU | adapter name and device ID |
| Driver | exact version |
| Model | filename, quantisation, SHA-256 |
| Workload | pp/tg sizes, context depth, batch/ubatch |
| Attention/KV | exact settings |
| Performance | pp tokens/s, tg tokens/s, median and run count |
| Stability | pass/fail, errors, temperature/power notes |

### 5. Decision gates

- **Fork is materially faster and stable:** use it as the working baseline; study its Xe-LPG kernel and allocation changes before deciding what to port.
- **Only selected workloads improve:** isolate those kernels and memory behaviours; avoid wholesale adoption.
- **Fork does not build or perform well on 135U:** debug the compatibility gap first; do not infer that the techniques are invalid.
- **NoGraphicsAPI remains a goal:** keep its compute/memory layer independent and compare any future implementation against the fork using identical workload definitions.

No kernel port or allocator rewrite should begin until the 135U measurements and source audit are reviewed.

## Next steps

1. Review and merge the Vulkan capability probe PR after its source/build review.
2. Run the probe on the 135U and retain its output.
3. Build upstream llama.cpp and the igpu fork on the 135U; capture the benchmark matrix above.
4. Audit the exact fork source files behind the strongest Xe-LPG results, then propose a narrow implementation PR with correctness tests and measurable acceptance criteria.
