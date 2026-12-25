// Frostfang's drawing in three dimensions, with Vulkan (plans/jadegate-plan.html, question 14), into
// a picture that Jade, which draws with OpenGL, lays in its window among all else it draws.
//
// The two know the same picture on the card. Vulkan makes it, in memory it can hand to another
// (VK_KHR_external_memory); OpenGL takes that memory in as a texture's (GL_EXT_memory_object), and
// Jade has the texture as one of its surfaces, so that whatever draws a Surface draws this. Two
// semaphores of the same kind (GL_EXT_semaphore) keep them apart, waited for by the card alone:
//
//   end of a 3D frame      Vulkan draws, then signals `drawn`; OpenGL waits for it before what it draws next
//   beginning of the next  OpenGL signals `read` after all it has been told to draw; Vulkan waits for it
//
// Handles may be shared so between two drivers' halves of one graphics card alone, which each knows
// by the same two numbers (its device's and its driver's UUID): the card Jade draws with is looked for
// first. Where there is no such card, or its driver has not all of this, the picture is copied: drawn
// by Vulkan, read into memory, sent to OpenGL, which waits for the card twice a frame. FF_3D_SHARE=0
// asks for that, to try it.
//
// Everything here is the main thread's, as Jade's drawing is.

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../builtins.h"
#include "../vm.h"
#include "../jade/gl.h"
#include "../jade/render.h"
#include "../jade/shared.h"
#ifndef _WIN32
#include <dlfcn.h>
#include <unistd.h>
#endif
#include "vulkan.h"

#include "../section_frostfang.h"  // last: this file's own code goes in its section (D161)

namespace ww {

namespace {

using namespace frostfang::vk;
using jade::gl;
using jade::Renderer;
using jade::Surface;

// FF_3D_TRACE=1: each step of starting the card and of making a picture is told on the error output as
// it begins, so that where a driver goes wrong, or down, the last one told says where.
void step(const std::string& what) {
    static const bool on = [] {
        const char* v = std::getenv("FF_3D_TRACE");
        return v != nullptr && std::strcmp(v, "1") == 0;
    }();
    if (!on) return;
    std::fprintf(stderr, "3D: %s\n", what.c_str());
    std::fflush(stderr);
}

// ---- OpenGL's half of the sharing ----

const GLenum kNumDeviceUuids = 0x9596, kDeviceUuid = 0x9597, kDriverUuid = 0x9598, kDedicatedMemory = 0x9581, kLayoutGeneral = 0x958D;
#ifdef _WIN32
const GLenum kOpaqueHandle = 0x9587;  // GL_HANDLE_TYPE_OPAQUE_WIN32_EXT
using SharedHandle = void*;
#else
const GLenum kOpaqueHandle = 0x9586;  // GL_HANDLE_TYPE_OPAQUE_FD_EXT
using SharedHandle = int;
#endif

struct GlSharing {
    GLenum(APIENTRY* GetError)() = nullptr;
    void(APIENTRY* GetUnsignedBytevEXT)(GLenum, GLubyte*) = nullptr;
    void(APIENTRY* GetUnsignedBytei_vEXT)(GLenum, GLuint, GLubyte*) = nullptr;
    void(APIENTRY* CreateMemoryObjectsEXT)(GLsizei, GLuint*) = nullptr;
    void(APIENTRY* DeleteMemoryObjectsEXT)(GLsizei, const GLuint*) = nullptr;
    void(APIENTRY* MemoryObjectParameterivEXT)(GLuint, GLenum, const GLint*) = nullptr;
    void(APIENTRY* TexStorageMem2DEXT)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLuint, uint64_t) = nullptr;
    void(APIENTRY* GenSemaphoresEXT)(GLsizei, GLuint*) = nullptr;
    void(APIENTRY* DeleteSemaphoresEXT)(GLsizei, const GLuint*) = nullptr;
    void(APIENTRY* WaitSemaphoreEXT)(GLuint, GLuint, const GLuint*, GLuint, const GLuint*, const GLenum*) = nullptr;
    void(APIENTRY* SignalSemaphoreEXT)(GLuint, GLuint, const GLuint*, GLuint, const GLuint*, const GLenum*) = nullptr;
    void(APIENTRY* Flush)() = nullptr;
    void(APIENTRY* ImportMemory)(GLuint, uint64_t, GLenum, SharedHandle) = nullptr;
    void(APIENTRY* ImportSemaphore)(GLuint, GLenum, SharedHandle) = nullptr;
};

// ---- The card ----

const uint32_t kFramesAhead = 2;     // frames told to the card before the first of them is waited for
const uint32_t kPushBytes = 128;     // what a program is told with each drawing; every card takes this many
const uint64_t kLongest = 10'000'000'000;  // nanoseconds: a card that has not finished in this time will not

struct Card {
    Api vk;
    GlSharing shared;
    VkInstance instance = nullptr;
    VkPhysicalDevice physical = nullptr;
    VkDevice device = nullptr;
    VkQueue queue = nullptr;
    uint32_t family = 0;
    VkPhysicalDeviceMemoryProperties memory{};
    VkPipelineLayout layout = nullptr;
    VkCommandPool pool = nullptr;
    std::array<VkCommandBuffer, kFramesAhead> commands{};
    std::array<VkFence, kFramesAhead> done{};
    uint32_t turn = 0;
    std::string name;
    uint32_t version = 0;
    bool sharing = false;
    std::string whyNot;  // why pictures are copied, where they are
};

struct Program3D {
    VkPipeline pipeline = nullptr;
};

// One picture drawn in 3D: what its Surface keeps (Surface::keeps).
struct Space {
    int width = 0, height = 0;
    VkImage image = nullptr;
    VkDeviceMemory memory = nullptr;
    VkImageView view = nullptr;
    // Shared with OpenGL.
    bool shared = false;
    VkSemaphore drawn = nullptr, read = nullptr;
    GLuint glMemory = 0, glDrawn = 0, glRead = 0, texture = 0;
    bool readPending = false;  // OpenGL has had the picture since Vulkan last drew it
#ifdef _WIN32
    // The handles OpenGL was given, held as long as the picture: AMD's driver opens them later, on a
    // thread of its own, and goes down where they are closed by then.
    std::vector<HANDLE> handles;
#endif
    // Copied through memory.
    VkBuffer buffer = nullptr;
    VkDeviceMemory bufferMemory = nullptr;
    void* pixels = nullptr;

    Space() = default;
    Space(const Space&) = delete;
    Space& operator=(const Space&) = delete;
    ~Space();
};

struct State {
    bool tried = false;
    std::string failure;
    std::unique_ptr<Card> card;
    std::map<int, std::weak_ptr<Space>> spaces;  // by their surface's number
    std::map<int64_t, Program3D> programs;
    int64_t next = 1;
    std::shared_ptr<Space> drawing;  // between spaceBegin and spaceEnd
    int drawingSurface = 0;
};

State& state() {
    static auto* made = new State();  // never destroyed, as draw.cpp's
    return *made;
}

std::mutex& releasedMutex() {
    static auto* m = new std::mutex();
    return *m;
}
std::vector<int64_t>& released() {
    static auto* ids = new std::vector<int64_t>();
    return *ids;
}
void releaseLater(int64_t id) {
    std::lock_guard<std::mutex> hold(releasedMutex());
    released().push_back(id);
}

Space::~Space() {
    Card& c = *state().card;
    c.vk.DeviceWaitIdle(c.device);
    if (glMemory != 0) c.shared.DeleteMemoryObjectsEXT(1, &glMemory);
    if (glDrawn != 0) c.shared.DeleteSemaphoresEXT(1, &glDrawn);
    if (glRead != 0) c.shared.DeleteSemaphoresEXT(1, &glRead);
#ifdef _WIN32
    if (!handles.empty()) glFinish();  // so that all that was to open them has
    for (HANDLE handle : handles) CloseHandle(handle);
#endif
    if (drawn != nullptr) c.vk.DestroySemaphore(c.device, drawn, nullptr);
    if (read != nullptr) c.vk.DestroySemaphore(c.device, read, nullptr);
    if (view != nullptr) c.vk.DestroyImageView(c.device, view, nullptr);
    if (image != nullptr) c.vk.DestroyImage(c.device, image, nullptr);
    if (memory != nullptr) c.vk.FreeMemory(c.device, memory, nullptr);
    if (buffer != nullptr) c.vk.DestroyBuffer(c.device, buffer, nullptr);
    if (bufferMemory != nullptr) c.vk.FreeMemory(c.device, bufferMemory, nullptr);
}

std::string said(const char* what, VkResult result) {
    const char* why = result == VK_ERROR_OUT_OF_DEVICE_MEMORY ? " (the graphics card is out of memory)"
                      : result == VK_ERROR_DEVICE_LOST        ? " (the graphics card stopped answering)"
                      : result == VK_TIMEOUT                  ? " (the graphics card did not finish)"
                                                              : "";
    return std::string("Vulkan: ") + what + " gave " + std::to_string(result) + why;
}

// ---- Starting ----

GetInstanceProcAddr systemLoader() {
#ifdef _WIN32
    HMODULE lib = LoadLibraryExW(L"vulkan-1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (lib == nullptr) return nullptr;
    return reinterpret_cast<GetInstanceProcAddr>(reinterpret_cast<void*>(GetProcAddress(lib, "vkGetInstanceProcAddr")));
#else
    void* lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (lib == nullptr) return nullptr;
    return reinterpret_cast<GetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
#endif
}

template <class F>
void take(F& slot, Function found) {
    slot = reinterpret_cast<F>(reinterpret_cast<void*>(found));
}
template <class F>
bool takeGl(F& slot, const char* name) {
    slot = reinterpret_cast<F>(jade::glFunction(name));
    return slot != nullptr;
}

// OpenGL's functions for sharing, and which card it draws with. False, with why, if it cannot.
bool glSharing(GlSharing& s, uint8_t device[16], uint8_t driver[16], std::string& why) {
    if (const char* asked = std::getenv("FF_3D_SHARE"); asked != nullptr && std::strcmp(asked, "0") == 0) {
        why = "FF_3D_SHARE=0";
        return false;
    }
#ifdef _WIN32
    const char* const wanted[] = {"GL_EXT_memory_object", "GL_EXT_semaphore", "GL_EXT_memory_object_win32", "GL_EXT_semaphore_win32"};
    const char *const memoryName = "glImportMemoryWin32HandleEXT", *const semaphoreName = "glImportSemaphoreWin32HandleEXT";
#else
    const char* const wanted[] = {"GL_EXT_memory_object", "GL_EXT_semaphore", "GL_EXT_memory_object_fd", "GL_EXT_semaphore_fd"};
    const char *const memoryName = "glImportMemoryFdEXT", *const semaphoreName = "glImportSemaphoreFdEXT";
#endif
    for (const char* name : wanted)
        if (!jade::glHasExtension(name)) {
            why = std::string("OpenGL's driver has no ") + name;
            return false;
        }
    const bool all = takeGl(s.GetError, "glGetError") && takeGl(s.GetUnsignedBytevEXT, "glGetUnsignedBytevEXT") &&
                     takeGl(s.GetUnsignedBytei_vEXT, "glGetUnsignedBytei_vEXT") && takeGl(s.CreateMemoryObjectsEXT, "glCreateMemoryObjectsEXT") &&
                     takeGl(s.DeleteMemoryObjectsEXT, "glDeleteMemoryObjectsEXT") && takeGl(s.MemoryObjectParameterivEXT, "glMemoryObjectParameterivEXT") &&
                     takeGl(s.TexStorageMem2DEXT, "glTexStorageMem2DEXT") && takeGl(s.GenSemaphoresEXT, "glGenSemaphoresEXT") &&
                     takeGl(s.DeleteSemaphoresEXT, "glDeleteSemaphoresEXT") && takeGl(s.WaitSemaphoreEXT, "glWaitSemaphoreEXT") &&
                     takeGl(s.SignalSemaphoreEXT, "glSignalSemaphoreEXT") && takeGl(s.Flush, "glFlush") && takeGl(s.ImportMemory, memoryName) &&
                     takeGl(s.ImportSemaphore, semaphoreName);
    if (!all) {
        why = "OpenGL's driver lacks a function for sharing memory";
        return false;
    }
    while (s.GetError() != 0) {}
    GLint devices = 0;
    glGetIntegerv(kNumDeviceUuids, &devices);
    if (devices < 1) {
        why = "OpenGL's driver does not say which card it draws with";
        return false;
    }
    s.GetUnsignedBytei_vEXT(kDeviceUuid, 0, device);
    s.GetUnsignedBytevEXT(kDriverUuid, driver);
    if (s.GetError() != 0) {
        why = "OpenGL's driver does not say which card it draws with";
        return false;
    }
    return true;
}

// Draws from this one's queues, with what is used of Vulkan here. The family of queues, or -1.
int familyFor(const Api& vk, VkPhysicalDevice device) {
    uint32_t count = 0;
    vk.GetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vk.GetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
    for (uint32_t i = 0; i < count; i++)
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && (families[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) return static_cast<int>(i);
    return -1;
}

bool deviceHas(const Api& vk, VkPhysicalDevice device, std::initializer_list<const char*> names) {
    uint32_t count = 0;
    vk.EnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> has(count);
    vk.EnumerateDeviceExtensionProperties(device, nullptr, &count, has.data());
    for (const char* name : names)
        if (std::none_of(has.begin(), has.end(), [&](const VkExtensionProperties& e) { return std::strcmp(e.extensionName, name) == 0; })) return false;
    return true;
}

// Which card OpenGL draws with, as start() is to look for it.
struct JadesCard {
    uint8_t device[16] = {}, driver[16] = {};
};

// Everything of Vulkan's starting, on a thread that nothing is drawn from (cardOf).
bool start(Card& c, const JadesCard& jades, std::string& error) {
    step("the system's Vulkan");
    const GetInstanceProcAddr find = systemLoader();
    if (find == nullptr) {
        error = "drawing in 3D needs Vulkan, which this machine does not have: a graphics card's driver brings it";
        return false;
    }
    Api& vk = c.vk;
#define FF_VK_FETCH(name, result, args) take(vk.name, find(nullptr, "vk" #name));
    FF_VK_GLOBAL(FF_VK_FETCH)
#undef FF_VK_FETCH
    uint32_t loader = 0;
    if (vk.CreateInstance == nullptr || vk.EnumerateInstanceVersion == nullptr || vk.EnumerateInstanceVersion(&loader) != VK_SUCCESS || loader < VK_API_VERSION_1_3) {
        error = "drawing in 3D needs Vulkan 1.3, and this machine's is older";
        return false;
    }
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "Frostfang", 1, "Frostfang", 1, VK_API_VERSION_1_3};
    VkInstanceCreateInfo instance{};
    instance.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instance.pApplicationInfo = &app;
    step("starting it");
    if (const VkResult r = vk.CreateInstance(&instance, nullptr, &c.instance); r != VK_SUCCESS) {
        error = said("starting", r);
        return false;
    }
    bool all = true;
#define FF_VK_FETCH(name, result, args)               \
    take(vk.name, find(c.instance, "vk" #name));      \
    all = all && vk.name != nullptr;
    FF_VK_INSTANCE(FF_VK_FETCH)
#undef FF_VK_FETCH
    GetDeviceProcAddr findInDevice = nullptr;
    take(findInDevice, find(c.instance, "vkGetDeviceProcAddr"));
    if (!all || findInDevice == nullptr) {
        error = "Vulkan here lacks a function it is to have";
        return false;
    }

    // The card: Jade's own where it can be told, or else the best there is.
    uint32_t count = 0;
    step(c.sharing ? "OpenGL says, and can share; the cards Vulkan has" : "not to be shared (" + c.whyNot + "); the cards Vulkan has");
    vk.EnumeratePhysicalDevices(c.instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vk.EnumeratePhysicalDevices(c.instance, &count, devices.data());
    int best = -1;
    bool bestIsJades = false;
    for (VkPhysicalDevice device : devices) {
        VkPhysicalDeviceIDProperties id{};
        id.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
        VkPhysicalDeviceProperties2 about{};
        about.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
        about.pNext = &id;
        vk.GetPhysicalDeviceProperties2(device, &about);
        step(std::string("  ") + about.properties.deviceName + ", kind " + std::to_string(about.properties.deviceType) + ", driver " + std::to_string(about.properties.driverVersion));
        if (about.properties.apiVersion < VK_API_VERSION_1_3) continue;
        VkPhysicalDeviceDynamicRenderingFeatures dynamic{};
        dynamic.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
        VkPhysicalDeviceFeatures2 features{};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features.pNext = &dynamic;
        vk.GetPhysicalDeviceFeatures2(device, &features);
        const int family = familyFor(vk, device);
        if (!dynamic.dynamicRendering || family < 0) continue;
        const bool isJades = c.sharing && std::memcmp(id.deviceUUID, jades.device, 16) == 0 && std::memcmp(id.driverUUID, jades.driver, 16) == 0;
        const uint32_t type = about.properties.deviceType;
        const int rank = isJades ? 5 : type == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 4 : type == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 3 : type == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU ? 2 : 1;
        if (rank <= best) continue;
        best = rank;
        bestIsJades = isJades;
        c.physical = device;
        c.family = static_cast<uint32_t>(family);
        c.name = about.properties.deviceName;
        c.version = about.properties.apiVersion;
    }
    if (best < 0) {
        error = devices.empty() ? "drawing in 3D needs a graphics card with Vulkan, and there is none here" : "drawing in 3D needs a graphics card with Vulkan 1.3, and none here has it";
        return false;
    }
    if (c.sharing && !bestIsJades) {
        c.sharing = false;
        c.whyNot = "Vulkan does not have the card OpenGL draws with";
    }
#ifdef _WIN32
    const char* const sharingNames[] = {"VK_KHR_external_memory_win32", "VK_KHR_external_semaphore_win32"};
#else
    const char* const sharingNames[] = {"VK_KHR_external_memory_fd", "VK_KHR_external_semaphore_fd"};
#endif
    if (c.sharing && !deviceHas(vk, c.physical, {sharingNames[0], sharingNames[1]})) {
        c.sharing = false;
        c.whyNot = "Vulkan's driver cannot hand its memory to another";
    }

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue{};
    queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue.queueFamilyIndex = c.family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkPhysicalDeviceDynamicRenderingFeatures dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
    dynamic.dynamicRendering = 1;
    VkDeviceCreateInfo device{};
    device.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    device.pNext = &dynamic;
    device.queueCreateInfoCount = 1;
    device.pQueueCreateInfos = &queue;
    device.enabledExtensionCount = c.sharing ? 2 : 0;
    device.ppEnabledExtensionNames = sharingNames;
    step(c.name + (c.sharing ? ", shared" : ", copied: " + c.whyNot));
    if (const VkResult r = vk.CreateDevice(c.physical, &device, nullptr, &c.device); r != VK_SUCCESS) {
        error = said("starting the graphics card", r);
        return false;
    }
#define FF_VK_FETCH(name, result, args)                  \
    take(vk.name, findInDevice(c.device, "vk" #name));   \
    all = all && vk.name != nullptr;
    FF_VK_DEVICE(FF_VK_FETCH)
    if (!all) {
        error = "Vulkan here lacks a function it is to have";
        return false;
    }
    if (c.sharing) {
        FF_VK_SHARING(FF_VK_FETCH)
        if (!all) {
            c.sharing = false;
            c.whyNot = "Vulkan's driver lacks a function for sharing memory";
        }
    }
#undef FF_VK_FETCH
    vk.GetDeviceQueue(c.device, c.family, 0, &c.queue);
    vk.GetPhysicalDeviceMemoryProperties(c.physical, &c.memory);

    const VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, kPushBytes};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &push;
    VkResult r = vk.CreatePipelineLayout(c.device, &layout, nullptr, &c.layout);
    const VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, c.family};
    if (r == VK_SUCCESS) r = vk.CreateCommandPool(c.device, &pool, nullptr, &c.pool);
    if (r == VK_SUCCESS) {
        const VkCommandBufferAllocateInfo buffers{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, c.pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, kFramesAhead};
        r = vk.AllocateCommandBuffers(c.device, &buffers, c.commands.data());
    }
    for (VkFence& fence : c.done) {
        const VkFlagsCreateInfo made{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
        if (r == VK_SUCCESS) r = vk.CreateFence(c.device, &made, nullptr, &fence);
    }
    if (r != VK_SUCCESS) {
        error = said("starting the graphics card", r);
        return false;
    }
    return true;
}

// The card, started when it is first asked for; and what the collector has let go of, let go of.
Card& cardOf(VM& vm) {
    Renderer& r = jade::drawingRenderer(vm);
    if (r.platform().remote()) throw vm.runtimeError(Thrown::IllegalStateException, "3D is not yet drawn for a game served to browsers");
    State& s = state();
    if (!s.tried) {
        s.tried = true;
        auto made = std::make_unique<Card>();
        // OpenGL is asked first, and Vulkan started on a thread of its own: starting it loads every
        // driver there is, and where a computer has two makers' cards, NVIDIA's (which is its OpenGL
        // too) spoils what AMD's OpenGL keeps for the thread it is loaded on, whose next call then
        // brings the program down.
        JadesCard jades;
        step("which card OpenGL draws with");
        made->sharing = glSharing(made->shared, jades.device, jades.driver, made->whyNot);
        bool started = false;
        std::thread([&] { started = start(*made, jades, s.failure); }).join();
        if (started) s.card = std::move(made);
    }
    if (s.card == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, s.failure);
    if (s.drawing != nullptr) return *s.card;  // what is let go of may be in what is being told to the card
    std::vector<int64_t> gone;
    {
        std::lock_guard<std::mutex> hold(releasedMutex());
        gone.swap(released());
    }
    bool waited = false;
    for (int64_t id : gone)
        if (auto found = s.programs.find(id); found != s.programs.end()) {
            if (!waited) s.card->vk.DeviceWaitIdle(s.card->device);  // it may be being drawn with
            waited = true;
            s.card->vk.DestroyPipeline(s.card->device, found->second.pipeline, nullptr);
            s.programs.erase(found);
        }
    return *s.card;
}

// ---- Pictures ----

// Which kind of memory: one of those `bits` allows with all of `flags`. -1 if none.
int memoryKind(const Card& c, uint32_t bits, VkFlags flags) {
    for (uint32_t i = 0; i < c.memory.memoryTypeCount; i++)
        if ((bits >> i & 1) != 0 && (c.memory.memoryTypes[i].propertyFlags & flags) == flags) return static_cast<int>(i);
    return -1;
}

const VkImageSubresourceRange kWhole{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

bool makeImage(Card& c, Space& s, bool shared, std::string& error) {
    const VkExternalMemoryImageCreateInfo external{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, nullptr, kSharedHandle};
    VkImageCreateInfo image{};
    image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image.pNext = shared ? &external : nullptr;
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = VK_FORMAT_R8G8B8A8_UNORM;
    image.extent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height), 1};
    image.mipLevels = image.arrayLayers = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.tiling = VK_IMAGE_TILING_OPTIMAL;
    image.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    step("a picture of " + std::to_string(s.width) + " by " + std::to_string(s.height) + (shared ? ", to be shared" : ", to be copied"));
    VkResult r = c.vk.CreateImage(c.device, &image, nullptr, &s.image);
    if (r != VK_SUCCESS) {
        error = said("making a picture", r);
        return false;
    }
    VkMemoryRequirements needs{};
    c.vk.GetImageMemoryRequirements(c.device, s.image, &needs);
    const VkExportMemoryAllocateInfo exported{VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, nullptr, kSharedHandle};
    const VkMemoryDedicatedAllocateInfo dedicated{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, shared ? &exported : nullptr, s.image, nullptr};
    int kind = memoryKind(c, needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (kind < 0) kind = memoryKind(c, needs.memoryTypeBits, 0);
    const VkMemoryAllocateInfo memory{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &dedicated, needs.size, static_cast<uint32_t>(std::max(kind, 0))};
    step("its memory, " + std::to_string(needs.size) + " bytes of kind " + std::to_string(kind));
    r = c.vk.AllocateMemory(c.device, &memory, nullptr, &s.memory);
    if (r == VK_SUCCESS) r = c.vk.BindImageMemory(c.device, s.image, s.memory, 0);
    VkImageViewCreateInfo view{};
    view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image = s.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = VK_FORMAT_R8G8B8A8_UNORM;
    view.subresourceRange = kWhole;
    if (r == VK_SUCCESS) r = c.vk.CreateImageView(c.device, &view, nullptr, &s.view);
    if (r != VK_SUCCESS) {
        error = said("making a picture", r);
        return false;
    }
    if (!shared) return true;

    // Its memory, handed to OpenGL as a texture's. On Windows the handle stays ours, to close when the
    // picture goes, on Linux OpenGL has it once it has taken it in.
    const VkMemoryGetHandleInfo which{
#ifdef _WIN32
        VK_STRUCTURE_TYPE_MEMORY_GET_WIN32_HANDLE_INFO_KHR,
#else
        VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,
#endif
        nullptr, s.memory, kSharedHandle};
    SharedHandle handle{};
    step("its handle");
#ifdef _WIN32
    r = c.vk.GetMemoryWin32HandleKHR(c.device, &which, &handle);
#else
    r = c.vk.GetMemoryFdKHR(c.device, &which, &handle);
#endif
    if (r != VK_SUCCESS) {
        error = said("handing a picture's memory to OpenGL", r);
        return false;
    }
    const GlSharing& g = c.shared;
    while (g.GetError() != 0) {}
    step("OpenGL's memory object");
    g.CreateMemoryObjectsEXT(1, &s.glMemory);
    const GLint yes = 1;
    g.MemoryObjectParameterivEXT(s.glMemory, kDedicatedMemory, &yes);
    step("the memory taken in");
    g.ImportMemory(s.glMemory, needs.size, kOpaqueHandle, handle);
    const bool taken = g.GetError() == 0;
#ifdef _WIN32
    s.handles.push_back(handle);
#else
    if (!taken) close(handle);
#endif
    if (!taken) {
        error = "OpenGL's driver did not take Vulkan's memory";
        return false;
    }
    glGenTextures(1, &s.texture);
    glBindTexture(GL_TEXTURE_2D, s.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, jade::kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, jade::kClampToEdge);
    step("a texture of it");
    g.TexStorageMem2DEXT(GL_TEXTURE_2D, 1, jade::kRgba8, s.width, s.height, s.glMemory, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (g.GetError() != 0) {
        error = "OpenGL's driver made no picture of Vulkan's memory";
        glDeleteTextures(1, &s.texture);
        return false;
    }
    return true;
}

bool makeSemaphore(Card& c, [[maybe_unused]] Space& s, VkSemaphore& made, GLuint& glMade, std::string& error) {
    const VkExportSemaphoreCreateInfo exported{VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO, nullptr, kSharedHandle};
    const VkFlagsCreateInfo info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &exported, 0};
    step("a semaphore");
    VkResult r = c.vk.CreateSemaphore(c.device, &info, nullptr, &made);
    SharedHandle handle{};
    if (r == VK_SUCCESS) {
#ifdef _WIN32
        const VkSemaphoreGetHandleInfo which{VK_STRUCTURE_TYPE_SEMAPHORE_GET_WIN32_HANDLE_INFO_KHR, nullptr, made, kSharedHandle};
        r = c.vk.GetSemaphoreWin32HandleKHR(c.device, &which, &handle);
#else
        const VkSemaphoreGetHandleInfo which{VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR, nullptr, made, kSharedHandle};
        r = c.vk.GetSemaphoreFdKHR(c.device, &which, &handle);
#endif
    }
    if (r != VK_SUCCESS) {
        error = said("handing a semaphore to OpenGL", r);
        return false;
    }
    step("the semaphore taken in");
    c.shared.GenSemaphoresEXT(1, &glMade);
    c.shared.ImportSemaphore(glMade, kOpaqueHandle, handle);
    const bool taken = c.shared.GetError() == 0;
#ifdef _WIN32
    s.handles.push_back(handle);
#else
    if (!taken) close(handle);
#endif
    if (!taken) error = "OpenGL's driver did not take Vulkan's semaphore";
    return taken;
}

// Room in memory for the picture on its way to OpenGL, where it is copied.
bool makeBuffer(Card& c, Space& s, std::string& error) {
    VkBufferCreateInfo buffer{};
    buffer.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer.size = static_cast<VkDeviceSize>(s.width) * static_cast<VkDeviceSize>(s.height) * 4;
    buffer.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkResult r = c.vk.CreateBuffer(c.device, &buffer, nullptr, &s.buffer);
    if (r == VK_SUCCESS) {
        VkMemoryRequirements needs{};
        c.vk.GetBufferMemoryRequirements(c.device, s.buffer, &needs);
        const VkFlags plain = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        int kind = memoryKind(c, needs.memoryTypeBits, plain | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);  // quick to read
        if (kind < 0) kind = memoryKind(c, needs.memoryTypeBits, plain);
        const VkMemoryAllocateInfo memory{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, needs.size, static_cast<uint32_t>(std::max(kind, 0))};
        r = c.vk.AllocateMemory(c.device, &memory, nullptr, &s.bufferMemory);
    }
    if (r == VK_SUCCESS) r = c.vk.BindBufferMemory(c.device, s.buffer, s.bufferMemory, 0);
    if (r == VK_SUCCESS) r = c.vk.MapMemory(c.device, s.bufferMemory, 0, ~VkDeviceSize{0}, 0, &s.pixels);
    if (r != VK_SUCCESS) error = said("making room for a picture", r);
    return r == VK_SUCCESS;
}

// A picture drawn on by Vulkan, as one of the renderer's surfaces: its number, 0 with `error` if it
// cannot be made.
int makeSpace(Card& c, Renderer& r, int width, int height, std::string& error) {
    int surface = 0;
    std::shared_ptr<Space> made;
    if (c.sharing) {
        made = std::make_shared<Space>();
        made->width = width;
        made->height = height;
        made->shared = true;
        std::string why;
        if (makeImage(c, *made, true, why) && makeSemaphore(c, *made, made->drawn, made->glDrawn, why) && makeSemaphore(c, *made, made->read, made->glRead, why)) {
            const GLuint texture = made->texture;
            step("a surface of the texture");
            surface = r.adoptSurface(texture, width, height, made);
            if (surface == 0) why = "OpenGL's driver does not draw on Vulkan's memory";
        } else if (made->texture != 0) {
            glDeleteTextures(1, &made->texture);
        }
        if (surface == 0) {
            c.sharing = false;  // and is not asked again
            c.whyNot = why;
        }
    }
    if (surface == 0) {
        made = std::make_shared<Space>();
        made->width = width;
        made->height = height;
        if (!makeImage(c, *made, false, error) || !makeBuffer(c, *made, error)) return 0;
        surface = r.createSurface(width, height);
        if (surface == 0) {
            error = "the graphics card cannot hold a picture of " + std::to_string(width) + " by " + std::to_string(height);
            return 0;
        }
        r.surface(surface)->keeps = made;
    }
    state().spaces[surface] = made;
    return surface;
}

// ---- Drawing ----

void barrier(Card& c, VkCommandBuffer commands, const Space& s, uint32_t from, uint32_t to, VkFlags fromStage, VkFlags toStage, VkFlags fromAccess, VkFlags toAccess,
             uint32_t toFamily = VK_QUEUE_FAMILY_IGNORED) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.srcAccessMask = fromAccess;
    b.dstAccessMask = toAccess;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = toFamily == VK_QUEUE_FAMILY_IGNORED ? VK_QUEUE_FAMILY_IGNORED : c.family;
    b.dstQueueFamilyIndex = toFamily;
    b.image = s.image;
    b.subresourceRange = kWhole;
    c.vk.CmdPipelineBarrier(commands, fromStage, toStage, 0, 0, nullptr, 0, nullptr, 1, &b);
}

VkResult begin(Card& c, Space& s, const float color[4]) {
    const VkFence fence = c.done[c.turn];
    VkResult r = c.vk.WaitForFences(c.device, 1, &fence, 1, kLongest);
    if (r != VK_SUCCESS) return r;
    const VkCommandBuffer commands = c.commands[c.turn];
    const VkCommandBufferBeginInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
    r = c.vk.BeginCommandBuffer(commands, &info);
    if (r != VK_SUCCESS) return r;
    // What it held is not wanted, all of it being drawn anew; so it is not taken back from OpenGL either.
    barrier(c, commands, s, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo target{};
    target.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    target.imageView = s.view;
    target.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    target.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    target.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    std::copy(color, color + 4, target.clearValue.color);
    VkRenderingInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea.extent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height)};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &target;
    c.vk.CmdBeginRendering(commands, &rendering);
    const VkViewport viewport{0, 0, static_cast<float>(s.width), static_cast<float>(s.height), 0, 1};
    c.vk.CmdSetViewport(commands, 0, 1, &viewport);
    c.vk.CmdSetScissor(commands, 0, 1, &rendering.renderArea);
    return VK_SUCCESS;
}

VkResult end(Card& c, Renderer& renderer, Space& s, int surface) {
    const VkCommandBuffer commands = c.commands[c.turn];
    const VkFence fence = c.done[c.turn];
    c.vk.CmdEndRendering(commands);
    if (s.shared) {
        barrier(c, commands, s, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0, VK_QUEUE_FAMILY_EXTERNAL);
    } else {
        barrier(c, commands, s, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height), 1};
        c.vk.CmdCopyImageToBuffer(commands, s.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s.buffer, 1, &copy);
        const VkMemoryBarrier toRead{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT};
        c.vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &toRead, 0, nullptr, 0, nullptr);
    }
    VkResult r = c.vk.EndCommandBuffer(commands);
    if (r != VK_SUCCESS) return r;

    // Disposed of while it was being drawn: OpenGL has nothing of it to wait for.
    const bool there = renderer.surface(surface) != nullptr;
    const GLenum layout = kLayoutGeneral;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands;
    const VkFlags waitAt = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    if (s.shared && there) {
        if (s.readPending) {
            renderer.flush();  // what Jade has yet to draw may be from the picture as it was
            c.shared.SignalSemaphoreEXT(s.glRead, 0, nullptr, 1, &s.texture, &layout);
            c.shared.Flush();
            submit.waitSemaphoreCount = 1;
            submit.pWaitSemaphores = &s.read;
            submit.pWaitDstStageMask = &waitAt;
        }
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &s.drawn;
    }
    c.vk.ResetFences(c.device, 1, &fence);
    r = c.vk.QueueSubmit(c.queue, 1, &submit, fence);
    if (r != VK_SUCCESS) return r;
    c.turn = (c.turn + 1) % kFramesAhead;
    if (!there) return VK_SUCCESS;
    if (s.shared) {
        c.shared.WaitSemaphoreEXT(s.glDrawn, 0, nullptr, 1, &s.texture, &layout);
        s.readPending = true;
        return VK_SUCCESS;
    }
    r = c.vk.WaitForFences(c.device, 1, &fence, 1, kLongest);
    if (r != VK_SUCCESS) return r;
    renderer.flush();
    glBindTexture(GL_TEXTURE_2D, renderer.surface(surface)->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, s.width, s.height, GL_RGBA, GL_UNSIGNED_BYTE, s.pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
    return VK_SUCCESS;
}

// A program: its two shaders and how what they draw is laid down, colours multiplied by their alpha.
VkResult makeProgram(Card& c, const std::vector<uint8_t>& vertex, const std::vector<uint8_t>& fragment, VkPipeline& made) {
    VkShaderModule modules[2] = {};
    VkResult r = VK_SUCCESS;
    const std::vector<uint8_t>* const code[2] = {&vertex, &fragment};
    for (int i = 0; i < 2 && r == VK_SUCCESS; i++) {
        std::vector<uint32_t> words(code[i]->size() / 4);
        std::memcpy(words.data(), code[i]->data(), words.size() * 4);
        const VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, words.size() * 4, words.data()};
        r = c.vk.CreateShaderModule(c.device, &info, nullptr, &modules[i]);
    }
    if (r == VK_SUCCESS) {
        VkPipelineShaderStageCreateInfo stages[2] = {};
        for (int i = 0; i < 2; i++) {
            stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].stage = i == 0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[i].module = modules[i];
            stages[i].pName = "main";
        }
        VkPipelineVertexInputStateCreateInfo vertices{};
        vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        VkPipelineInputAssemblyStateCreateInfo assembly{};
        assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{};
        viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{};  // filled, both sides shown
        raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{};
        samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        const VkPipelineColorBlendAttachmentState over{1, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, 0, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, 0, 0xF};
        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = 1;
        blend.pAttachments = &over;
        const uint32_t set[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{};
        dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = set;
        const uint32_t format = VK_FORMAT_R8G8B8A8_UNORM;
        VkPipelineRenderingCreateInfo rendering{};
        rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &vertices;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pColorBlendState = &blend;
        info.pDynamicState = &dynamic;
        info.layout = c.layout;
        info.basePipelineIndex = -1;
        r = c.vk.CreateGraphicsPipelines(c.device, nullptr, 1, &info, nullptr, &made);
    }
    for (VkShaderModule m : modules)
        if (m != nullptr) c.vk.DestroyShaderModule(c.device, m, nullptr);
    return r;
}

const ObjBytes& spirvOf(VM& vm, Value v, const char* what) {
    if (!v.isObjType(ObjType::Bytes)) throw vm.runtimeError(Thrown::ClassCastException, std::string("expected Bytes for the ") + what);
    const ObjBytes& bytes = *asBytes(v);
    const uint8_t magic[4] = {0x03, 0x02, 0x23, 0x07};
    if (bytes.data.size() < 20 || bytes.data.size() % 4 != 0 || std::memcmp(bytes.data.data(), magic, 4) != 0)
        throw vm.runtimeError(Thrown::IllegalArgumentException, std::string("the ") + what + " is not SPIR-V");
    return bytes;
}

}  // namespace

void registerFrostfangSpace(VM& vm, ObjClass* lib) {
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        lib->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("frostfang.") + name, minArgs, maxArgs, fn)));
    };

    // spaceCard(): the card 3D is drawn with: its name, the Vulkan it has, and why pictures are copied
    // to OpenGL, null where they are shared.
    def("spaceCard", 0, 0, [](VM& vm, int, Value*) -> Value {
        const Card& c = cardOf(vm);
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        list->values().push_back(vm.str(c.name));
        list->values().push_back(vm.str(std::to_string(c.version >> 22 & 0x7F) + "." + std::to_string(c.version >> 12 & 0x3FF) + "." + std::to_string(c.version & 0xFFF)));
        list->values().push_back(c.sharing ? Value::null() : vm.str(c.whyNot));
        return Value::object(list);
    });
    // spaceMake(width, height): a picture of so many pixels to draw in 3D, clear: a Surface's handle.
    def("spaceMake", 2, 2, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        Renderer& r = jade::drawingRenderer(vm);
        const int64_t w = vm.toInt(args[0], "width"), h = vm.toInt(args[1], "height");
        const int64_t most = r.maxSurfaceSize();
        if (w < 1 || h < 1 || w > most || h > most)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a picture on the graphics card is from 1 to " + std::to_string(most) + " pixels each way, not " +
                                                                        std::to_string(w) + " by " + std::to_string(h));
        if (state().drawing != nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "a picture is being drawn in 3D: another is made before or after it");
        for (auto at = state().spaces.begin(); at != state().spaces.end();) at = at->second.expired() ? state().spaces.erase(at) : std::next(at);
        std::string error;
        const int surface = makeSpace(c, r, static_cast<int>(w), static_cast<int>(h), error);
        if (surface == 0) throw vm.runtimeError(Thrown::IllegalStateException, error);
        // Clear, as any new picture is.
        step("drawn clear");
        const float none[4] = {0, 0, 0, 0};
        const std::shared_ptr<Space> made = state().spaces[surface].lock();
        VkResult result = begin(c, *made, none);
        if (result == VK_SUCCESS) result = end(c, r, *made, surface);
        if (result != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalStateException, said("drawing", result));
        step("it is made");
        return jade::drawingValue(vm, surface);
    });
    // spaceProgram(vertex, fragment): a program from its two shaders in SPIR-V, "main" in each. What
    // it is told with each drawing is a push constant of up to 128 bytes, in either.
    def("spaceProgram", 2, 2, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const ObjBytes& vertex = spirvOf(vm, args[0], "vertex shader");
        const ObjBytes& fragment = spirvOf(vm, args[1], "fragment shader");
        Program3D made;
        if (const VkResult r = makeProgram(c, vertex.data, fragment.data, made.pipeline); r != VK_SUCCESS)
            throw vm.runtimeError(Thrown::IllegalArgumentException, said("making a program of these shaders", r));
        const int64_t id = state().next++;
        state().programs[id] = made;
        return Value::object(vm.alloc<ObjResource>("program", id, &releaseLater));
    });
    // spaceBegin(picture, red, green, blue, alpha): begins drawing it anew over a colour (0 to 1, not
    // multiplied by its alpha). One picture at a time.
    def("spaceBegin", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        State& s = state();
        const int surface = jade::drawingSurface(vm, args[0], true);
        auto found = s.spaces.find(surface);
        const std::shared_ptr<Space> space = found != s.spaces.end() ? found->second.lock() : nullptr;
        if (space == nullptr) throw vm.runtimeError(Thrown::IllegalArgumentException, "the picture is not one drawn in 3D");
        if (s.drawing != nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "a picture is being drawn in 3D already");
        float color[4];
        for (int i = 0; i < 4; i++) color[i] = static_cast<float>(std::clamp(vm.toNumber(args[1 + i], "colour"), 0.0, 1.0));
        for (int i = 0; i < 3; i++) color[i] *= color[3];
        if (const VkResult r = begin(c, *space, color); r != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalStateException, said("drawing", r));
        s.drawing = space;
        s.drawingSurface = surface;
        return Value::null();
    });
    // spaceDraw(program, vertices, instances, numbers): triangles of so many corners, told these numbers.
    def("spaceDraw", 4, 4, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        State& s = state();
        if (s.drawing == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "no picture is being drawn in 3D");
        if (!args[0].isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, "expected a program");
        auto program = s.programs.find(static_cast<const ObjResource*>(args[0].as.obj)->id);
        if (program == s.programs.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the program has been disposed of");
        const int32_t vertices = vm.toInt32(args[1], "vertices"), instances = vm.toInt32(args[2], "instances");
        if (vertices < 0 || instances < 0) throw vm.runtimeError(Thrown::IllegalArgumentException, "a count of what to draw is below zero");
        if (!args[3].isObjType(ObjType::Bytes) || asBytes(args[3])->data.size() > kPushBytes || asBytes(args[3])->data.size() % 4 != 0)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a program is told up to 32 numbers");
        const std::vector<uint8_t>& numbers = asBytes(args[3])->data;
        const VkCommandBuffer commands = c.commands[c.turn];
        c.vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, program->second.pipeline);
        if (!numbers.empty())
            c.vk.CmdPushConstants(commands, c.layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, static_cast<uint32_t>(numbers.size()), numbers.data());
        c.vk.CmdDraw(commands, static_cast<uint32_t>(vertices), static_cast<uint32_t>(instances), 0, 0);
        return Value::null();
    });
    // spaceEnd(): the picture is drawn, and what draws the Surface from now on draws it.
    def("spaceEnd", 0, 0, [](VM& vm, int, Value*) -> Value {
        Card& c = cardOf(vm);
        State& s = state();
        if (s.drawing == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "no picture is being drawn in 3D");
        const std::shared_ptr<Space> space = std::move(s.drawing);
        s.drawing = nullptr;
        if (const VkResult r = end(c, jade::drawingRenderer(vm), *space, s.drawingSurface); r != VK_SUCCESS)
            throw vm.runtimeError(Thrown::IllegalStateException, said("drawing", r));
        return Value::null();
    });
}

}  // namespace ww
