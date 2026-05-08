//
// Created by andy on 5/6/26.
//

module;
#include <unordered_set>
#include <vulkan/vulkan_raii.hpp>

#include <GLFW/glfw3.h>

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include "neuron/version.hpp"

#ifndef NEURON_DEFAULT_ENABLE_VALIDATION_LAYERS
#ifdef NDEBUG
#define NEURON_DEFAULT_ENABLE_VALIDATION_LAYERS (false)
#else
#define NEURON_DEFAULT_ENABLE_VALIDATION_LAYERS (true)
#endif
#endif

export module neuron;

namespace neuron {
    export class Instance;
    export class RenderDevice;
    export class Window;
    export class DebugController;

    export struct Version {
        uint32_t major, minor, patch;
    };

    export struct QueueFamilySupport {};

    export struct PhysicalDeviceSupport {};

    constexpr int PDSCORE_INVALID_OPTION =
            INT32_MIN; // This is used for any physical devices which don't meet engine requirements.
    constexpr int PDSCORE_GPU_TYPE_OTHER = 0;
    constexpr int PDSCORE_GPU_TYPE_ = 0;

    vk::Bool32 default_debug_logger(vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                    vk::DebugUtilsMessageTypeFlagsEXT messageTypes,
                                    vk::DebugUtilsMessengerCallbackDataEXT const *pCallbackData, void *pUserData);

    int _score_physical_device(const vk::raii::PhysicalDevice &device) {}

    vk::raii::PhysicalDevice rdev_default_selector(const std::vector<vk::raii::PhysicalDevice> &devices,
                                                   const std::shared_ptr<Window> &window) {
        vk::raii::PhysicalDevice best_dev = devices[0];
    }

    export struct RenderDeviceOptions {
        std::function<vk::raii::PhysicalDevice(const std::vector<vk::raii::PhysicalDevice> &,
                                               const std::shared_ptr<Window> &)>
                selector = rdev_default_selector;
    };

    export struct InstanceOptions {
        std::string application_name = "";
        Version application_version{0, 0, 0};
        bool enable_validation_layers = NEURON_DEFAULT_ENABLE_VALIDATION_LAYERS;
        vk::PFN_DebugUtilsMessengerCallbackEXT debug_messenger_callback = default_debug_logger;
        std::unordered_set<uint32_t> initial_validation_message_blacklist;
    };

    export class DebugController {
    public:
        DebugController() { _debug_logger = spdlog::stdout_color_mt("validation"); }

        DebugController(const DebugController &other) = delete;
        DebugController(DebugController &&other) noexcept = delete;
        DebugController &operator=(const DebugController &other) = delete;
        DebugController &operator=(DebugController &&other) noexcept = delete;

        void hide_validation_message_id(const uint32_t id) { _validation_id_blacklist.insert(id); }

        void show_validation_message_id(const uint32_t id) { _validation_id_blacklist.erase(id); }

        bool is_validation_message_id_shown(const uint32_t id) const { return !_validation_id_blacklist.contains(id); }

        const std::shared_ptr<spdlog::logger> &logger() const { return _debug_logger; }

    private:
        std::shared_ptr<spdlog::logger> _debug_logger;
        std::unordered_set<uint32_t> _validation_id_blacklist;
    };

    export class Instance {
        inline static Instance *s_instance;
        DebugController _debug_controller;
        vk::raii::Context _context;
        vk::raii::Instance _instance{nullptr};
        vk::raii::DebugUtilsMessengerEXT _debug_messenger{nullptr};

    public:
        inline static void init(const InstanceOptions &options = {}) { s_instance = new Instance(options); }

        inline static void cleanup() { delete s_instance; }

        inline static const Instance &get() { return *s_instance; }

        inline static const Instance *get_ptr() { return s_instance; }

        [[nodiscard]] DebugController &debug_controller() { return _debug_controller; }
        [[nodiscard]] const DebugController &debug_controller() const { return _debug_controller; }

    private:
        explicit Instance(const InstanceOptions &options = {}) {
            if (!glfwVulkanSupported())
                throw std::runtime_error("Vulkan support not available!");

            for (const uint32_t &i: options.initial_validation_message_blacklist) {
                _debug_controller.hide_validation_message_id(i);
            }

            vk::ApplicationInfo app_info{};
            app_info.apiVersion = VK_API_VERSION_1_4;
            app_info.applicationVersion =
                    VK_MAKE_API_VERSION(0, options.application_version.major, options.application_version.minor,
                                        options.application_version.patch);
            app_info.pApplicationName = options.application_name.c_str();
            app_info.engineVersion =
                    VK_MAKE_API_VERSION(0, NEURON_VERSION_MAJOR, NEURON_VERSION_MINOR, NEURON_VERSION_PATCH);
            app_info.pEngineName = "Neuron Engine";

            vk::InstanceCreateInfo create_info{};
            std::vector<const char *> extensions, layers;
            create_info.ppEnabledExtensionNames = glfwGetRequiredInstanceExtensions(&create_info.enabledExtensionCount);
            create_info.pApplicationInfo = &app_info;

            vk::DebugUtilsMessengerCreateInfoEXT debug_create_info{};
            bool init_debug = false;
            if (options.enable_validation_layers && options.debug_messenger_callback != nullptr) {
                init_debug = true;
                debug_create_info.messageType = vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
                                                vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
                                                vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation;
                debug_create_info.messageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT::eError |
                                                    vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                                                    vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo |
                                                    vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose;
                debug_create_info.pUserData = &_debug_controller;
                debug_create_info.pfnUserCallback = options.debug_messenger_callback;
                create_info.pNext = &debug_create_info;
                extensions.reserve(create_info.enabledExtensionCount + 1);
                std::copy_n(create_info.ppEnabledExtensionNames, create_info.enabledExtensionCount,
                            std::back_inserter(extensions));
                extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
                create_info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
                create_info.ppEnabledExtensionNames = extensions.data();
                layers.push_back("VK_LAYER_KHRONOS_validation");
                create_info.ppEnabledLayerNames = layers.data();
                create_info.enabledLayerCount = static_cast<uint32_t>(layers.size());
            }

            VULKAN_HPP_DEFAULT_DISPATCHER.init();
            _instance = _context.createInstance(create_info);
            VULKAN_HPP_DEFAULT_DISPATCHER.init(*_instance);

            if (init_debug) {
                _debug_messenger = _instance.createDebugUtilsMessengerEXT(debug_create_info);
            }
        }
    };

    export class Window : public std::enable_shared_from_this<Window> {
    public:
    private:
    };

    export class RenderDevice : public std::enable_shared_from_this<RenderDevice> {
        /**
         *
         * @param window A window which can be passed in and used to check if a render device is compatible (ensures
         * that it can present to that window's surface)
         */
        RenderDevice(const std::shared_ptr<Window> &window) {}

    public:
        static inline std::shared_ptr<RenderDevice> create() {}

        ~RenderDevice() = default;

    private:
        vk::raii::Context _context;
        vk::raii::Instance _instance{nullptr};
    };


    export void libinit(const InstanceOptions &options = {}) {
        spdlog::set_level(spdlog::level::debug);
        if (!glfwInit()) {
            throw std::runtime_error("Failed to initialize GLFW!");
        }
        Instance::init(options);
    }

    export void libterminate() {
        Instance::cleanup();
        glfwTerminate();
        spdlog::shutdown();
    }

    export template<void (*f)()>
    int run(const InstanceOptions &options = {}) {
        try {
            libinit(options);
            f();
            libterminate();
        } catch (std::exception &e) {
            spdlog::critical(e.what());
            spdlog::shutdown();
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }

    vk::Bool32 default_debug_logger(vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                    vk::DebugUtilsMessageTypeFlagsEXT messageTypes,
                                    vk::DebugUtilsMessengerCallbackDataEXT const *pCallbackData, void *pUserData) {
        spdlog::level::level_enum level;
        switch (messageSeverity) {
            case vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose:
                level = spdlog::level::debug;
                break;
            case vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo:
                level = spdlog::level::info;
                break;
            case vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning:
                level = spdlog::level::warn;
                break;
            case vk::DebugUtilsMessageSeverityFlagBitsEXT::eError:
                level = spdlog::level::err;
                break;
            default:
                level = spdlog::level::debug;
                break;
        }

        if (pUserData) {
            const auto controller = static_cast<const DebugController *>(pUserData);
            if (controller->is_validation_message_id_shown(pCallbackData->messageIdNumber)) {
                controller->logger()->log(level, "({}) [{} ({})] {}", vk::to_string(messageTypes),
                                          pCallbackData->pMessageIdName, pCallbackData->messageIdNumber,
                                          pCallbackData->pMessage);
            }
        } else {
            spdlog::log(level, "({}) [{} ({})] {}", vk::to_string(messageTypes), pCallbackData->pMessageIdName,
                        pCallbackData->messageIdNumber, pCallbackData->pMessage);
        }

        return vk::False;
    }
} // namespace neuron
