# Inference development tools

## Vulkan capability probe

The probe enumerates Vulkan physical devices independently of NoGraphicsAPI device creation. It reports:

- Adapter name, vendor/device IDs, device type, Vulkan API and driver versions.
- Queue-family flags, queue counts, and timestamp support.
- Memory heap sizes and memory-type property flags.
- Extension availability relevant to compute inference and the existing graphics backend.
- Whether the current NoGraphicsAPI headless device-creation path succeeds.

The extension list is an inventory, not a complete feature test. An advertised extension does not prove that every required feature is enabled or that a workload is supported. The probe deliberately does not change the existing graphics device baseline.

### Build

Configure with the repository's normal Windows Vulkan toolchain:

```powershell
cmake -S . -B build-inference -G "Visual Studio 17 2022" -A x64 -DNOGRAPHICSAPI_BUILD_INFERENCE_TOOLS=ON
cmake --build build-inference --config Release --target inference_vulkan_probe
```

Run:

```powershell
.\build-inference\inference\Release\inference_vulkan_probe.exe
```

The tool requires a Vulkan 1.4.357+ SDK and a working Vulkan loader/driver. Run it on the target Intel Core Ultra 5 135U. A CI build can validate compilation only; it cannot establish the target adapter's extension support, memory properties, or runtime device-creation result.

### Interpretation

- A compute-capable queue is necessary for inference dispatch, but does not establish support for the existing NoGraphicsAPI device baseline.
- `VK_EXT_mesh_shader` is currently required by NoGraphicsAPI device creation even though an inference-only runtime does not need mesh shaders.
- `VK_EXT_descriptor_buffer` and `VK_EXT_descriptor_heap` are alternative descriptor paths in this repository; the latter also requires its related untyped-pointer support.
- `HOST_VISIBLE | DEVICE_LOCAL | HOST_COHERENT` is a useful UMA memory candidate, not a bandwidth guarantee. Phase 2 will measure actual allocation and transfer behaviour.
- The final section attempts the existing headless NoGraphicsAPI device path and prints its result. If that fails while Vulkan enumeration shows a usable compute queue, record the output before proposing a separate compute-only device path.