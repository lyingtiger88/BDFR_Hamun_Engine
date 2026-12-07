/* SPDX-FileCopyrightText: 2022 Blender Authors
 * SPDX-FileCopyrightText: 2026 BDFR Hamun Engine contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Driver checks adapted from Blender vk_backend.cc (blob b809129a10f67d2344bb8e838207b58f164b91e3).
 */
#include <Hamun/Core/Log.hpp>
#include <Hamun/RHI/RHI.hpp>
#if defined(HAMUN_HAS_VULKAN)
#include <vulkan/vulkan.h>
#include <vector>
#endif

namespace Hamun::RHI {
#if defined(HAMUN_HAS_VULKAN)
static bool GPU_vulkan_is_supported_driver(VkPhysicalDevice vk_physical_device)
{
  /* Check for known faulty drivers. */
  VkPhysicalDeviceProperties2 vk_physical_device_properties = {};
  VkPhysicalDeviceDriverProperties vk_physical_device_driver_properties = {};
  vk_physical_device_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
  vk_physical_device_driver_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
  vk_physical_device_properties.pNext = &vk_physical_device_driver_properties;
  vkGetPhysicalDeviceProperties2(vk_physical_device, &vk_physical_device_properties);

#ifdef _WIN32
  /* Intel IRIS on 10th gen CPU (and older) crashes with drivers before 101.2140 due to multiple
   * driver issues.
   *
   * 1) Workbench is working, but EEVEE pipelines are failing. Calling vkCreateGraphicsPipelines
   * for certain EEVEE shaders (Shadow, Deferred rendering) would return with VK_SUCCESS, but
   * without a created VkPipeline handle.
   *
   * 2) When vkCmdBeginRendering is called some requirements need to be met, that can only be met
   * when actually calling a vkCmdDraw* command. According to the Vulkan specs the requirements
   * should only be met when calling a vkCmdDraw* command.
   */
  if (vk_physical_device_driver_properties.driverID == VK_DRIVER_ID_INTEL_PROPRIETARY_WINDOWS &&
      vk_physical_device_properties.properties.deviceType ==
          VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
  {
    const uint32_t driver_version = vk_physical_device_properties.properties.driverVersion;
    uint32_t driver_version_major = driver_version >> 14u;
    uint32_t driver_version_minor = driver_version & 0x3fffu;
    if (driver_version_major < 101 || (driver_version_major == 101 && driver_version_minor < 2140))
    {
      return false;
    }
  }
#endif

#ifndef _WIN32
  /* NVIDIA drivers below 550 don't work on Linux. When sending command to the GPU there is not
   * always a reply back when they are finished. The issue is reported on the Internet many times,
   * but there is no mention of a solution. This means that on Linux we can only support GTX900 and
   * or use MesaNVK.
   */
  uint32_t conformance_version = VK_MAKE_API_VERSION(
      vk_physical_device_driver_properties.conformanceVersion.major,
      vk_physical_device_driver_properties.conformanceVersion.minor,
      vk_physical_device_driver_properties.conformanceVersion.subminor,
      vk_physical_device_driver_properties.conformanceVersion.patch);
  if (vk_physical_device_driver_properties.driverID == VK_DRIVER_ID_NVIDIA_PROPRIETARY &&
      conformance_version < VK_MAKE_API_VERSION(1, 3, 7, 2))
  {
    return false;
  }

  /* NVIDIA driver 580.76.05 doesn't start using specific Wayland configurations #144625. There are
   * multiple reports also not Blender related and NVIDIA mentions that a new driver will be
   * released. It is unclear if that driver will fix our issue. For now disabling this driver on
   * Linux. This also disables it for configurations that are working as well (including X11). */
  if (vk_physical_device_driver_properties.driverID == VK_DRIVER_ID_NVIDIA_PROPRIETARY &&
      ((std::string_view(vk_physical_device_driver_properties.driverInfo).find("580.76.5", 0) !=
        std::string_view::npos) ||
       (std::string_view(vk_physical_device_driver_properties.driverInfo).find("580.76.05", 0) !=
        std::string_view::npos)))
  {
    return false;
  }
#endif

#ifdef _WIN32
  if (vk_physical_device_driver_properties.driverID == VK_DRIVER_ID_QUALCOMM_PROPRIETARY) {
    /* Any Qualcomm driver older than 31.0.112.0 will not be capable of running blender due
     * to an issue in their semaphore timeline implementation. The driver could return
     * timelines that have not been provided by Blender. As Blender uses timelines for resource
     * management this resulted in resources to be destroyed, that are still in use. */

    /* Public version 31.0.112 uses vulkan driver version 512.827.0. */
    const uint32_t driver_version = vk_physical_device_properties.properties.driverVersion;
    constexpr uint32_t version_31_0_112 = VK_MAKE_VERSION(512, 827, 0);
    if (driver_version < version_31_0_112) {
      // Caller reports rejected devices.
      return false;
    }
  }
#endif

  return true;
}


#endif

class VulkanBackend final : public IBackend {
public:
    ~VulkanBackend() override { Shutdown(); }
    std::string_view Name() const noexcept override { return "Vulkan"; }
    BackendType Type() const noexcept override { return BackendType::Vulkan; }
    const Capabilities& Caps() const noexcept override { return caps_; }
    const AdapterInfo& Adapter() const noexcept override { return adapter_; }

    bool Initialize(const BackendCreateInfo& info) override
    {
        Shutdown();
#if defined(HAMUN_HAS_VULKAN)
        // This milestone is headless only. Never advertise a usable viewport.
        if (info.nativeWindowHandle) return false;
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "Hamun";
        app.pEngineName = "Hamun";
        app.apiVersion = VK_API_VERSION_1_2;
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.pApplicationInfo = &app;
        const char* layer = "VK_LAYER_KHRONOS_validation";
        if (info.enableValidation) {
            uint32_t count = 0;
            if (vkEnumerateInstanceLayerProperties(&count, nullptr) == VK_SUCCESS) {
                std::vector<VkLayerProperties> layers(count);
                if (vkEnumerateInstanceLayerProperties(&count, layers.data()) == VK_SUCCESS)
                    for (const auto& p : layers)
                        if (std::string_view(p.layerName) == layer) {
                            ci.enabledLayerCount = 1;
                            ci.ppEnabledLayerNames = &layer;
                            break;
                        }
            }
        }
        if (vkCreateInstance(&ci, nullptr, &instance_) != VK_SUCCESS) return Fail();
        uint32_t count = 0;
        if (vkEnumeratePhysicalDevices(instance_, &count, nullptr) != VK_SUCCESS || !count) return Fail();
        std::vector<VkPhysicalDevice> devices(count);
        if (vkEnumeratePhysicalDevices(instance_, &count, devices.data()) != VK_SUCCESS) return Fail();
        for (auto physical : devices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(physical, &props);
            if (props.apiVersion < VK_API_VERSION_1_2 || !GPU_vulkan_is_supported_driver(physical)) continue;
            uint32_t n = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, nullptr);
            std::vector<VkQueueFamilyProperties> queues(n);
            vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, queues.data());
            for (uint32_t i = 0; i < n; ++i) {
                if (!queues[i].queueCount || !(queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
                float priority = 1.0f;
                VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
                qi.queueFamilyIndex = i;
                qi.queueCount = 1;
                qi.pQueuePriorities = &priority;
                VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
                di.queueCreateInfoCount = 1;
                di.pQueueCreateInfos = &qi;
                if (vkCreateDevice(physical, &di, nullptr, &device_) != VK_SUCCESS) { device_ = VK_NULL_HANDLE; continue; }
                vkGetDeviceQueue(device_, i, 0, &queue_);
                adapter_.name = props.deviceName;
                adapter_.vendorId = props.vendorID;
                adapter_.deviceId = props.deviceID;
                VkPhysicalDeviceMemoryProperties memory{};
                vkGetPhysicalDeviceMemoryProperties(physical, &memory);
                for (uint32_t h = 0; h < memory.memoryHeapCount; ++h)
                    if (memory.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                        adapter_.dedicatedVideoMemory += memory.memoryHeaps[h].size;
                // RHI capabilities remain false until corresponding commands are implemented.
                Core::Log(Core::LogLevel::Info, "Vulkan headless logical device initialized.");
                return true;
            }
        }
        return Fail();
#else
        (void)info;
        return false;
#endif
    }

    void Shutdown() override {
#if defined(HAMUN_HAS_VULKAN)
        if (device_) { vkDeviceWaitIdle(device_); vkDestroyDevice(device_, nullptr); }
        if (instance_) vkDestroyInstance(instance_, nullptr);
        device_ = VK_NULL_HANDLE; instance_ = VK_NULL_HANDLE; queue_ = VK_NULL_HANDLE;
#endif
        adapter_ = {}; caps_ = {};
    }
    void* NativeDeviceHandle() noexcept override {
#if defined(HAMUN_HAS_VULKAN)
        return reinterpret_cast<void*>(device_);
#else
        return nullptr;
#endif
    }
    void* NativeCommandQueueHandle() noexcept override {
#if defined(HAMUN_HAS_VULKAN)
        return reinterpret_cast<void*>(queue_);
#else
        return nullptr;
#endif
    }
    std::unique_ptr<IBuffer> CreateBuffer(const BufferDesc&) override { return {}; }
    std::unique_ptr<ITexture> CreateTexture(const TextureDesc&) override { return {}; }
    std::unique_ptr<ISampler> CreateSampler(const SamplerDesc&) override { return {}; }
    std::unique_ptr<IShader> CreateShader(const ShaderDesc&) override { return {}; }
    std::unique_ptr<IPipeline> CreateGraphicsPipeline(const GraphicsPipelineDesc&) override { return {}; }
    ICommandList* BeginFrame() override { return nullptr; }
    bool SubmitFrame() override { return false; }
    ISwapChain* SwapChain() noexcept override { return nullptr; }
    IFence* FrameFence() noexcept override { return nullptr; }
private:
    bool Fail() { Shutdown(); return false; }
    Capabilities caps_{};
    AdapterInfo adapter_{};
#if defined(HAMUN_HAS_VULKAN)
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
#endif
};
std::unique_ptr<IBackend> CreateVulkanBackend() { return std::make_unique<VulkanBackend>(); }
} // namespace Hamun::RHI
