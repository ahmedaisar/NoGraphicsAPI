#include <NoGraphicsAPI/NoGraphicsAPI.hpp>
#include <vulkan/vulkan.h>

#include <stdio.h>
#include <string.h>

static bool has_extension(VkPhysicalDevice device, const char* name)
{
    uint32 count = 0;
    if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr) != VK_SUCCESS)
        return false;

    VkExtensionProperties extensions[512] = {};
    if (count > 512)
        count = 512;
    if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions) != VK_SUCCESS)
        return false;

    for (uint32 i = 0; i < count; ++i)
        if (strcmp(extensions[i].extensionName, name) == 0)
            return true;
    return false;
}

static void print_extension(VkPhysicalDevice device, const char* name)
{
    printf("  %-42s %s\n", name, has_extension(device, name) ? "available" : "not advertised");
}

static void error_callback(const char* message, bool fatal) noexcept
{
    printf("NoGraphicsAPI diagnostic (%s): %s\n", fatal ? "fatal" : "info", message);
}

int main()
{
    VkApplicationInfo application_info{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "NoGraphicsAPI inference capability probe",
        .applicationVersion = VK_MAKE_API_VERSION(0, 1, 0, 0),
        .pEngineName = "NoGraphicsAPI",
        .engineVersion = VK_MAKE_API_VERSION(0, 1, 0, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };
    VkInstanceCreateInfo instance_info{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &application_info,
    };

    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = vkCreateInstance(&instance_info, nullptr, &instance);
    if (result != VK_SUCCESS)
    {
        printf("ERROR: vkCreateInstance failed (%d)\n", result);
        return 1;
    }

    uint32 device_count = 0;
    result = vkEnumeratePhysicalDevices(instance, &device_count, nullptr);
    if (result != VK_SUCCESS || device_count == 0)
    {
        printf("ERROR: no Vulkan physical devices (result %d, count %u)\n", result, device_count);
        vkDestroyInstance(instance, nullptr);
        return 2;
    }

    VkPhysicalDevice devices[16] = {};
    if (device_count > 16)
        device_count = 16;
    result = vkEnumeratePhysicalDevices(instance, &device_count, devices);
    if (result != VK_SUCCESS)
    {
        printf("ERROR: vkEnumeratePhysicalDevices failed (%d)\n", result);
        vkDestroyInstance(instance, nullptr);
        return 3;
    }

    printf("NoGraphicsAPI inference capability probe\n");
    printf("Physical devices: %u\n", device_count);

    for (uint32 i = 0; i < device_count; ++i)
    {
        VkPhysicalDeviceProperties properties{};
        VkPhysicalDeviceFeatures features{};
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceProperties(devices[i], &properties);
        vkGetPhysicalDeviceFeatures(devices[i], &features);
        vkGetPhysicalDeviceMemoryProperties(devices[i], &memory);

        printf("\n[device %u] %s\n", i, properties.deviceName);
        printf("  vendor/device ID: 0x%04x / 0x%04x\n", properties.vendorID, properties.deviceID);
        printf("  device type: %u\n", static_cast<uint32>(properties.deviceType));
        printf("  Vulkan API: %u.%u.%u\n", VK_API_VERSION_MAJOR(properties.apiVersion),
               VK_API_VERSION_MINOR(properties.apiVersion), VK_API_VERSION_PATCH(properties.apiVersion));
        printf("  driver version: 0x%08x\n", properties.driverVersion);
        printf("  computeShader: %s\n", features.computeShader ? "yes" : "no");
        printf("  shaderInt16: %s, shaderInt64: %s, shaderFloat64: %s\n", features.shaderInt16 ? "yes" : "no",
               features.shaderInt64 ? "yes" : "no", features.shaderFloat64 ? "yes" : "no");
        printf("  max compute workgroup invocations: %u\n", properties.limits.maxComputeWorkGroupInvocations);

        uint32 queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_count, nullptr);
        VkQueueFamilyProperties queues[32] = {};
        if (queue_count > 32)
            queue_count = 32;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_count, queues);
        bool has_compute_queue = false;
        for (uint32 q = 0; q < queue_count; ++q)
            has_compute_queue |= (queues[q].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
        printf("  queue families: %u; compute queue: %s\n", queue_count, has_compute_queue ? "yes" : "no");
        for (uint32 q = 0; q < queue_count; ++q)
            printf("    [%u] flags=0x%x queues=%u timestampBits=%u%s\n", q, queues[q].queueFlags,
                   queues[q].queueCount, queues[q].timestampValidBits,
                   (queues[q].queueFlags & VK_QUEUE_COMPUTE_BIT) ? " compute" : "");

        printf("  memory heaps: %u\n", memory.memoryHeapCount);
        for (uint32 h = 0; h < memory.memoryHeapCount; ++h)
            printf("    [%u] size=%llu MiB flags=0x%x\n", h,
                   static_cast<unsigned long long>(memory.memoryHeaps[h].size / (1024ull * 1024ull)),
                   memory.memoryHeaps[h].flags);
        printf("  memory types: %u\n", memory.memoryTypeCount);
        for (uint32 t = 0; t < memory.memoryTypeCount; ++t)
            printf("    [%u] heap=%u flags=0x%x%s%s%s\n", t, memory.memoryTypes[t].heapIndex,
                   memory.memoryTypes[t].propertyFlags,
                   (memory.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) ? " device-local" : "",
                   (memory.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) ? " host-visible" : "",
                   (memory.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) ? " coherent" : "");

        printf("  relevant extensions:\n");
        print_extension(devices[i], "VK_EXT_mesh_shader");
        print_extension(devices[i], "VK_EXT_descriptor_buffer");
        print_extension(devices[i], "VK_EXT_descriptor_heap");
        print_extension(devices[i], "VK_KHR_shader_untyped_pointers");
        print_extension(devices[i], "VK_KHR_buffer_device_address");
        print_extension(devices[i], "VK_KHR_timeline_semaphore");
        print_extension(devices[i], "VK_KHR_synchronization2");
        print_extension(devices[i], "VK_KHR_16bit_storage");
        print_extension(devices[i], "VK_KHR_shader_float16_int8");
    }

    vkDestroyInstance(instance, nullptr);

    printf("\n[NoGraphicsAPI existing headless device path]\n");
    gpu::set_error_callback(error_callback);
    const gpu::DeviceInit init = gpu::create_device();
    if (!init.device)
    {
        printf("  creation failed; error enum=%u\n", static_cast<uint32>(init.error));
        return 4;
    }

    const gpu::DeviceCaps& caps = gpu::get_device_caps(init.device);
    printf("  creation succeeded: %s\n", caps.device_name ? caps.device_name : "(unnamed)");
    printf("  queues: general=%u compute-only=%u copy-only=%u total=%u\n", caps.general_queue_count,
           caps.compute_queue_count, caps.copy_queue_count, caps.queue_count);
    printf("  descriptor-buffer fallback: %s\n", caps.descriptor_buffer_fallback ? "yes" : "no");
    gpu::wait_idle(init.device);
    gpu::destroy_device(init.device);
    return 0;
}
