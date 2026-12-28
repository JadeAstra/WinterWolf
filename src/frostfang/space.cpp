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
const VkFlags kStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;  // what is told things: all
const uint32_t kStamps = 128;       // how many times a turn the card's clock is read
const uint64_t kLongest = 10'000'000'000;  // nanoseconds: a card that has not finished in this time will not

// A buffer on the card, or in memory that both the card and the program reach (`mapped`).
struct Memory {
    VkBuffer buffer = nullptr;
    VkDeviceMemory memory = nullptr;
    uint8_t* mapped = nullptr;
    uint64_t size = 0;
};

// Something timed by the card's clock: which two times it was read.
struct Stretch {
    std::string name;
    uint32_t from, to;
};

// What belongs to one of the frames told to the card at once, and is free again once it is done.
struct Turn {
    std::vector<VkDescriptorPool> pools;
    size_t pool = 0;                     // the one sets are taken from
    std::vector<Memory> uploads;         // what goes to the card, a block after another
    size_t upload = 0;
    uint64_t uploaded = 0;               // how much of that block is taken
    std::vector<VkPipeline> pipelines;   // let go of while the card may still be at them
    std::vector<Memory> buffers;
    VkQueryPool stamps = nullptr;        // the card's clock, read when it comes to them
    std::vector<Stretch> timed;
    uint32_t stamped = 0;
    bool pictured = false;               // a picture is drawn in it: how long all of it takes is told
};

// How a program is told things: so many buffers, and its numbers.
struct Layout {
    VkDescriptorSetLayout set = nullptr;
    VkPipelineLayout layout = nullptr;
};

struct Card {
    Api vk;
    GlSharing shared;
    VkInstance instance = nullptr;
    VkPhysicalDevice physical = nullptr;
    VkDevice device = nullptr;
    VkQueue queue = nullptr;
    uint32_t family = 0;
    VkPhysicalDeviceMemoryProperties memory{};
    VkPhysicalDeviceLimits limits{};
    VkFlags oneDepth = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;  // how a pixel's many depths become one
    std::map<uint32_t, Layout> layouts;  // by how many buffers
    VkCommandPool pool = nullptr;
    std::array<VkCommandBuffer, kFramesAhead> commands{};
    std::array<VkFence, kFramesAhead> done{};
    std::array<Turn, kFramesAhead> turns;
    uint32_t turn = 0;
    uint64_t turned = 0;        // how many turns there have been
    bool open = false;          // things are being told to the card, in commands[turn]
    // Everything the card does before a `gap` is done, and seen, before what comes after it. A buffer
    // knows after which gap it was last written and read, and so whether another is needed first.
    uint64_t gaps = 1;
    uint64_t told = 0;          // how much since open(): works and copies, and the bytes taken along
    uint64_t taken = 0;
    bool written = false;       // a buffer was, since the last
    Memory back;                // what is read from the card comes here
    std::map<std::string, double> times;  // milliseconds each stretch took, of the last that are done
    bool clock = false;         // the card has one
    std::string name;
    uint32_t version = 0;
    bool sharing = false;
    std::string whyNot;  // why pictures are copied, where they are
};

struct Program3D {
    VkPipeline pipeline = nullptr;       // what works; one that draws has one for each kind of picture
    std::map<uint32_t, VkPipeline> drawing;  // by how many samples to the pixel
    std::vector<uint8_t> vertex, fragment;
    bool hides = true;       // what is farther off and drawn after it
    bool works = false;      // a Compute3D, no Program3D
    uint32_t told = 0;       // bytes of numbers
    std::vector<bool> buffers;  // whether it writes in each
};
struct Buffer3D {
    Memory memory;
    uint64_t writtenAt = 0, readAt = 0;  // after which gap (Card::gaps)
};

// An image the card draws on, that nothing else sees.
struct Layer {
    VkImage image = nullptr;
    VkDeviceMemory memory = nullptr;
    VkImageView view = nullptr;
};

// One picture drawn in 3D: what its Surface keeps (Surface::keeps).
struct Space {
    int width = 0, height = 0;
    VkImage image = nullptr;
    VkDeviceMemory memory = nullptr;
    VkImageView view = nullptr;
    // How near each pixel is: 1 at the eye, 0 where nothing is. With more than one sample to the pixel,
    // both are drawn on layers of so many, and brought together in `image` and `depth`.
    uint32_t samples = 1;
    Layer depth, manyColors, manyDepths;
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
    std::map<int64_t, Buffer3D> buffers;
    int64_t next = 1;
    std::shared_ptr<Space> drawing;  // between spaceBegin and spaceEnd
    bool on = false;                 // the card is being told to draw on it now: not while it works in between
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
    for (const Layer& l : {depth, manyColors, manyDepths}) {
        if (l.view != nullptr) c.vk.DestroyImageView(c.device, l.view, nullptr);
        if (l.image != nullptr) c.vk.DestroyImage(c.device, l.image, nullptr);
        if (l.memory != nullptr) c.vk.FreeMemory(c.device, l.memory, nullptr);
    }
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
        VkPhysicalDeviceDepthStencilResolveProperties resolves{};
        resolves.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_STENCIL_RESOLVE_PROPERTIES;
        id.pNext = &resolves;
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
        c.limits = about.properties.limits;
        // (The least near of a pixel's samples, so that who asks what is hidden is told of nothing that shows in some of them;
        // the first of them is the one way every card has.)
        const char* const depth = std::getenv("FF_3D_DEPTH");
        const bool first = depth != nullptr && std::strcmp(depth, "first") == 0;
        c.oneDepth = !first && (resolves.supportedDepthResolveModes & VK_RESOLVE_MODE_MIN_BIT) != 0 ? VK_RESOLVE_MODE_MIN_BIT : VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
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
    // What a program reads outside a buffer is nought or something else of the buffer's, and what it
    // writes outside goes nowhere. Every card has this.
    VkPhysicalDeviceFeatures features{};
    features.robustBufferAccess = 1;
    device.pEnabledFeatures = &features;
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

    step("buffers up to " + std::to_string(c.limits.maxStorageBufferRange) + " bytes, groups up to " + std::to_string(c.limits.maxComputeWorkGroupInvocations) + " (" +
         std::to_string(c.limits.maxComputeWorkGroupSize[0]) + " by " + std::to_string(c.limits.maxComputeWorkGroupSize[1]) + " by " +
         std::to_string(c.limits.maxComputeWorkGroupSize[2]) + ") sharing " + std::to_string(c.limits.maxComputeSharedMemorySize) + " bytes, " +
         std::to_string(c.limits.maxComputeWorkGroupCount[0]) + " of them at once");
    const VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, c.family};
    VkResult r = vk.CreateCommandPool(c.device, &pool, nullptr, &c.pool);
    if (r == VK_SUCCESS) {
        const VkCommandBufferAllocateInfo buffers{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, c.pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, kFramesAhead};
        r = vk.AllocateCommandBuffers(c.device, &buffers, c.commands.data());
    }
    vk.GetPhysicalDeviceQueueFamilyProperties(c.physical, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vk.GetPhysicalDeviceQueueFamilyProperties(c.physical, &count, families.data());
    c.clock = families[c.family].timestampValidBits == 64 && c.limits.timestampPeriod > 0;
    for (Turn& t : c.turns) {
        const VkQueryPoolCreateInfo stamps{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, nullptr, 0, VK_QUERY_TYPE_TIMESTAMP, kStamps, 0};
        if (r == VK_SUCCESS && c.clock) r = vk.CreateQueryPool(c.device, &stamps, nullptr, &t.stamps);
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

// Lets go of a program or a buffer, once the card is done with what it has been told so far.
void letGo(State& s, int64_t id) {
    Card& c = *s.card;
    // Told of last in what is being told now, or else in what was told last.
    Turn& last = c.turns[c.open ? c.turn : (c.turn + kFramesAhead - 1) % kFramesAhead];
    if (auto found = s.programs.find(id); found != s.programs.end()) {
        if (found->second.pipeline != nullptr) last.pipelines.push_back(found->second.pipeline);
        for (const auto& [samples, pipeline] : found->second.drawing) last.pipelines.push_back(pipeline);
        s.programs.erase(found);
    } else if (auto buffer = s.buffers.find(id); buffer != s.buffers.end()) {
        last.buffers.push_back(buffer->second.memory);
        s.buffers.erase(buffer);
    }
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
    std::vector<int64_t> gone;
    {
        std::lock_guard<std::mutex> hold(releasedMutex());
        gone.swap(released());
    }
    for (int64_t id : gone) letGo(s, id);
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

// A layer of so many samples to the pixel, for colours or for how near each is.
VkResult makeLayer(Card& c, const Space& s, uint32_t samples, bool depth, Layer& made) {
    VkImageCreateInfo image{};
    image.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = depth ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    image.extent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height), 1};
    image.mipLevels = image.arrayLayers = 1;
    image.samples = samples;
    image.tiling = VK_IMAGE_TILING_OPTIMAL;
    image.usage = depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | (samples == 1 ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0) : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    VkResult r = c.vk.CreateImage(c.device, &image, nullptr, &made.image);
    if (r != VK_SUCCESS) return r;
    VkMemoryRequirements needs{};
    c.vk.GetImageMemoryRequirements(c.device, made.image, &needs);
    int kind = memoryKind(c, needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (kind < 0) kind = memoryKind(c, needs.memoryTypeBits, 0);
    const VkMemoryAllocateInfo memory{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, needs.size, static_cast<uint32_t>(std::max(kind, 0))};
    r = c.vk.AllocateMemory(c.device, &memory, nullptr, &made.memory);
    if (r == VK_SUCCESS) r = c.vk.BindImageMemory(c.device, made.image, made.memory, 0);
    VkImageViewCreateInfo view{};
    view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image = made.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = image.format;
    view.subresourceRange = {depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    if (r == VK_SUCCESS) r = c.vk.CreateImageView(c.device, &view, nullptr, &made.view);
    return r;
}

// The layers a picture is drawn on beside its own. (What is made of them when one cannot be goes with the Space.)
bool makeLayers(Card& c, Space& s, std::string& error) {
    step("how near each pixel is, and " + std::to_string(s.samples) + " samples to the pixel");
    VkResult r = makeLayer(c, s, 1, true, s.depth);
    if (r == VK_SUCCESS && s.samples > 1) r = makeLayer(c, s, s.samples, false, s.manyColors);
    if (r == VK_SUCCESS && s.samples > 1) r = makeLayer(c, s, s.samples, true, s.manyDepths);
    if (r != VK_SUCCESS) error = said("making a picture", r);
    return r == VK_SUCCESS;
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
int makeSpace(Card& c, Renderer& r, int width, int height, uint32_t samples, std::string& error) {
    int surface = 0;
    std::shared_ptr<Space> made;
    if (c.sharing) {
        made = std::make_shared<Space>();
        made->width = width;
        made->height = height;
        made->samples = samples;
        made->shared = true;
        std::string why;
        if (makeImage(c, *made, true, why) && makeLayers(c, *made, why) && makeSemaphore(c, *made, made->drawn, made->glDrawn, why) && makeSemaphore(c, *made, made->read, made->glRead, why)) {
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
        made->samples = samples;
        if (!makeImage(c, *made, false, error) || !makeLayers(c, *made, error) || !makeBuffer(c, *made, error)) return 0;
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

void destroy(Card& c, const Memory& m) {
    if (m.buffer != nullptr) c.vk.DestroyBuffer(c.device, m.buffer, nullptr);
    if (m.memory != nullptr) c.vk.FreeMemory(c.device, m.memory, nullptr);
}

// The card reads its clock once it has done what it was told so far: which time of the turn's this is.
uint32_t stamp(Card& c) {
    Turn& t = c.turns[c.turn];
    c.vk.CmdWriteTimestamp(c.commands[c.turn], VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, t.stamps, t.stamped);
    return t.stamped++;
}

// Begins telling the card things, if it is not being told already: the turn's from before is waited
// for, and what belonged to it is free.
VkResult open(Card& c) {
    if (c.open) return VK_SUCCESS;
    const VkFence fence = c.done[c.turn];
    VkResult r = c.vk.WaitForFences(c.device, 1, &fence, 1, kLongest);
    if (r != VK_SUCCESS) return r;
    Turn& t = c.turns[c.turn];
    for (VkPipeline p : t.pipelines) c.vk.DestroyPipeline(c.device, p, nullptr);
    for (const Memory& m : t.buffers) destroy(c, m);
    t.pipelines.clear();
    t.buffers.clear();
    for (VkDescriptorPool p : t.pools) c.vk.ResetDescriptorPool(c.device, p, 0);
    t.pool = t.upload = 0;
    t.uploaded = 0;
    if (t.stamped > 0) {
        std::array<uint64_t, kStamps> at{};
        if (c.vk.GetQueryPoolResults(c.device, t.stamps, 0, t.stamped, t.stamped * sizeof(uint64_t), at.data(), sizeof(uint64_t), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
            std::map<std::string, double> sums;  // (one done more than once in a turn: all of it)
            for (const Stretch& one : t.timed) sums[one.name] += static_cast<double>(at[one.to] - at[one.from]) * static_cast<double>(c.limits.timestampPeriod) / 1e6;
            for (const auto& [name, ms] : sums) c.times[name] = ms;
        }
    }
    t.timed.clear();
    t.stamped = 0;
    t.pictured = false;
    const VkCommandBufferBeginInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
    r = c.vk.BeginCommandBuffer(c.commands[c.turn], &info);
    c.open = r == VK_SUCCESS;
    c.told = c.taken = 0;
    c.turned++;
    if (c.open && c.clock) {
        c.vk.CmdResetQueryPool(c.commands[c.turn], t.stamps, 0, kStamps);
        stamp(c);
    }
    return r;
}

// Gives the card what it has been told; `submit` has what it waits for and says when it is done.
VkResult submitted(Card& c, VkSubmitInfo submit = {}) {
    c.open = false;
    const VkCommandBuffer commands = c.commands[c.turn];
    const VkFence fence = c.done[c.turn];
    if (c.clock && c.turns[c.turn].pictured) c.turns[c.turn].timed.push_back({"all", 0, stamp(c)});
    VkResult r = c.vk.EndCommandBuffer(commands);
    if (r != VK_SUCCESS) return r;
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands;
    c.vk.ResetFences(c.device, 1, &fence);
    r = c.vk.QueueSubmit(c.queue, 1, &submit, fence);
    if (r == VK_SUCCESS) c.turn = (c.turn + 1) % kFramesAhead;
    return r;
}

// The card gets on with what it has been told once that is much, though no picture ends and nothing
// is read: a program that only works does not pile it up.
VkResult getOn(Card& c, uint64_t bytes) {
    c.taken += bytes;
    if (state().drawing != nullptr) return VK_SUCCESS;  // (its end sends it)
    if (++c.told < 512 && c.taken < (64u << 20)) return VK_SUCCESS;
    return submitted(c);
}

// What was told before it is done, and seen, before what comes after.
void gap(Card& c) {
    const VkMemoryBarrier all{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    c.vk.CmdPipelineBarrier(c.commands[c.turn], VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &all, 0, nullptr, 0, nullptr);
    c.gaps++;
    c.written = false;
}

// An image of a picture's put to another use, after all told before and before all after.
void change(Card& c, VkImage image, VkFlags aspect, uint32_t from, uint32_t to) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image;
    b.subresourceRange = {aspect, 0, 1, 0, 1};
    c.vk.CmdPipelineBarrier(c.commands[c.turn], VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
}

enum class Together { No, Colors, Depths };

// What is told from here on draws on the picture: anew over a colour, or, with none, over what is there.
// `together` says what is brought together, of the many samples to a pixel, once that is done.
void drawOn(Card& c, const Space& s, const float* color, Together together = Together::No) {
    const VkCommandBuffer commands = c.commands[c.turn];
    const bool many = s.samples > 1;
    VkRenderingAttachmentInfo colors{}, depths{};
    colors.sType = depths.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colors.imageView = many ? s.manyColors.view : s.view;
    colors.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    depths.imageView = many ? s.manyDepths.view : s.depth.view;
    depths.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    colors.loadOp = depths.loadOp = color != nullptr ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    colors.storeOp = depths.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    if (color != nullptr) std::copy(color, color + 4, colors.clearValue.color);  // (and nothing near: 0)
    if (together == Together::Colors) {
        colors.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        colors.resolveImageView = s.view;
        colors.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    } else if (together == Together::Depths) {
        depths.resolveMode = c.oneDepth;
        depths.resolveImageView = s.depth.view;
        depths.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    }
    VkRenderingInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea.extent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height)};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &colors;
    rendering.pDepthAttachment = &depths;
    c.vk.CmdBeginRendering(commands, &rendering);
    const VkViewport viewport{0, 0, static_cast<float>(s.width), static_cast<float>(s.height), 0, 1};
    c.vk.CmdSetViewport(commands, 0, 1, &viewport);
    c.vk.CmdSetScissor(commands, 0, 1, &rendering.renderArea);
}

VkResult begin(Card& c, Space& s, const float color[4]) {
    if (const VkResult r = open(c); r != VK_SUCCESS) return r;
    if (c.written) gap(c);  // which buffers will be drawn from is not known yet, and it is too late once drawing
    // What it held is not wanted, all of it being drawn anew; so it is not taken back from OpenGL either.
    barrier(c, c.commands[c.turn], s, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    change(c, s.depth.image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    if (s.samples > 1) {
        change(c, s.manyColors.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        change(c, s.manyDepths.image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }
    drawOn(c, s, color);
    return VK_SUCCESS;
}

// Something other than drawing is to be told: the picture being drawn, if one is, waits, all drawn so far done.
void aside(Card& c) {
    State& s = state();
    if (s.drawing == nullptr || !s.on) return;
    c.vk.CmdEndRendering(c.commands[c.turn]);
    s.on = false;
    gap(c);
}
// And is gone on with, all told in between done.
void goOn(Card& c) {
    State& s = state();
    if (s.on) return;
    if (c.written) gap(c);
    drawOn(c, *s.drawing, nullptr);
    s.on = true;
}
// Brings the many samples of each pixel together. Not while the card is told to draw.
void bring(Card& c, const Space& s, Together what) {
    gap(c);
    drawOn(c, s, nullptr, what);
    c.vk.CmdEndRendering(c.commands[c.turn]);
}

VkResult end(Card& c, Renderer& renderer, Space& s, int surface) {
    const VkCommandBuffer commands = c.commands[c.turn];
    const VkFence fence = c.done[c.turn];
    if (state().on) c.vk.CmdEndRendering(commands);
    state().on = false;
    if (s.samples > 1) bring(c, s, Together::Colors);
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
    // Disposed of while it was being drawn: OpenGL has nothing of it to wait for.
    const bool there = renderer.surface(surface) != nullptr;
    const GLenum layout = kLayoutGeneral;
    VkSubmitInfo submit{};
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
    VkResult r = submitted(c, submit);
    if (r != VK_SUCCESS) return r;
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

// ---- Buffers ----

VkResult makeMemory(Card& c, uint64_t size, VkFlags usage, bool reached, Memory& made) {
    made = {};
    made.size = size;
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkResult r = c.vk.CreateBuffer(c.device, &info, nullptr, &made.buffer);
    if (r != VK_SUCCESS) return r;
    VkMemoryRequirements needs{};
    c.vk.GetBufferMemoryRequirements(c.device, made.buffer, &needs);
    const VkFlags plain = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    int kind = memoryKind(c, needs.memoryTypeBits, !reached ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT : (usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) != 0 ? plain | VK_MEMORY_PROPERTY_HOST_CACHED_BIT : plain);
    if (kind < 0) kind = memoryKind(c, needs.memoryTypeBits, reached ? plain : 0);
    const VkMemoryAllocateInfo memory{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, needs.size, static_cast<uint32_t>(std::max(kind, 0))};
    r = c.vk.AllocateMemory(c.device, &memory, nullptr, &made.memory);
    if (r == VK_SUCCESS) r = c.vk.BindBufferMemory(c.device, made.buffer, made.memory, 0);
    if (r == VK_SUCCESS && reached) {
        void* at = nullptr;
        r = c.vk.MapMemory(c.device, made.memory, 0, ~uint64_t{0}, 0, &at);
        made.mapped = static_cast<uint8_t*>(at);
    }
    if (r != VK_SUCCESS) {
        destroy(c, made);
        made = {};
    }
    return r;
}

// A buffer is about to be read or written by what the card is told next: what was told before is
// done first, where the two may meet.
void use(Card& c, Buffer3D& b, bool write) {
    if (b.writtenAt == c.gaps || (write && b.readAt == c.gaps)) gap(c);
}
void used(Card& c, Buffer3D& b, bool write) {
    b.readAt = c.gaps;
    if (write) {
        b.writtenAt = c.gaps;
        c.written = true;
    }
}

// Bytes taken along with what the card is being told: where to copy them from.
VkResult takeAlong(Card& c, const uint8_t* bytes, uint64_t count, VkBuffer& from, uint64_t& at) {
    Turn& t = c.turns[c.turn];
    while (t.upload < t.uploads.size() && t.uploaded + count > t.uploads[t.upload].size) {
        t.upload++;
        t.uploaded = 0;
    }
    if (t.upload == t.uploads.size()) {
        Memory more;
        if (const VkResult r = makeMemory(c, std::max<uint64_t>(count, 1 << 20), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, more); r != VK_SUCCESS) return r;
        t.uploads.push_back(more);
    }
    from = t.uploads[t.upload].buffer;
    at = t.uploaded;
    std::memcpy(t.uploads[t.upload].mapped + at, bytes, count);
    t.uploaded += (count + 15) / 16 * 16;
    return VK_SUCCESS;
}

// ---- Programs ----

// How programs with so many buffers are told things: made once.
VkResult layoutFor(Card& c, uint32_t buffers, Layout& found) {
    if (auto had = c.layouts.find(buffers); had != c.layouts.end()) {
        found = had->second;
        return VK_SUCCESS;
    }
    std::vector<VkDescriptorSetLayoutBinding> bindings(buffers);
    for (uint32_t i = 0; i < buffers; i++) bindings[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, kStages, nullptr};
    const VkDescriptorSetLayoutCreateInfo set{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, buffers, bindings.data()};
    Layout made;
    VkResult r = c.vk.CreateDescriptorSetLayout(c.device, &set, nullptr, &made.set);
    if (r != VK_SUCCESS) return r;
    const VkPushConstantRange push{kStages, 0, kPushBytes};
    const VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &made.set, 1, &push};
    r = c.vk.CreatePipelineLayout(c.device, &layout, nullptr, &made.layout);
    if (r != VK_SUCCESS) return r;
    c.layouts[buffers] = found = made;
    return VK_SUCCESS;
}

VkResult makeModule(Card& c, const std::vector<uint8_t>& code, VkShaderModule& made) {
    std::vector<uint32_t> words(code.size() / 4);
    std::memcpy(words.data(), code.data(), words.size() * 4);
    const VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, words.size() * 4, words.data()};
    return c.vk.CreateShaderModule(c.device, &info, nullptr, &made);
}

VkResult makeCompute(Card& c, const std::vector<uint8_t>& work, VkPipelineLayout layout, VkPipeline& made) {
    VkShaderModule module = nullptr;
    VkResult r = makeModule(c, work, module);
    if (r != VK_SUCCESS) return r;
    VkComputePipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    info.stage.module = module;
    info.stage.pName = "main";
    info.layout = layout;
    info.basePipelineIndex = -1;
    r = c.vk.CreateComputePipelines(c.device, nullptr, 1, &info, nullptr, &made);
    c.vk.DestroyShaderModule(c.device, module, nullptr);
    return r;
}

// A program for drawing: its two shaders and how what they draw is laid down, colours multiplied by their alpha.
// What it draws hides what is farther off, and, where it `hides`, also that drawn after it.
VkResult makeProgram(Card& c, const Program3D& p, VkPipelineLayout layout, uint32_t samplesEach, VkPipeline& made) {
    VkShaderModule modules[2] = {};
    VkResult r = VK_SUCCESS;
    const std::vector<uint8_t>* const code[2] = {&p.vertex, &p.fragment};
    for (int i = 0; i < 2 && r == VK_SUCCESS; i++) r = makeModule(c, *code[i], modules[i]);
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
        samples.rasterizationSamples = samplesEach;
        VkPipelineDepthStencilStateCreateInfo nearer{};
        nearer.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        nearer.depthTestEnable = 1;
        nearer.depthWriteEnable = p.hides ? 1 : 0;
        nearer.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
        nearer.maxDepthBounds = 1;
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
        rendering.depthAttachmentFormat = VK_FORMAT_D32_SFLOAT;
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
        info.pDepthStencilState = &nearer;
        info.pColorBlendState = &blend;
        info.pDynamicState = &dynamic;
        info.layout = layout;
        info.basePipelineIndex = -1;
        r = c.vk.CreateGraphicsPipelines(c.device, nullptr, 1, &info, nullptr, &made);
    }
    for (VkShaderModule m : modules)
        if (m != nullptr) c.vk.DestroyShaderModule(c.device, m, nullptr);
    return r;
}

// The program as it draws on pictures of so many samples to the pixel: made when it first does.
VkResult drawingWith(Card& c, Program3D& p, uint32_t samples, VkPipeline& found) {
    if (auto had = p.drawing.find(samples); had != p.drawing.end()) {
        found = had->second;
        return VK_SUCCESS;
    }
    Layout layout;
    VkResult r = layoutFor(c, static_cast<uint32_t>(p.buffers.size()), layout);
    if (r == VK_SUCCESS) r = makeProgram(c, p, layout.layout, samples, found);
    if (r == VK_SUCCESS) p.drawing[samples] = found;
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

// Tells the card which program is next, its buffers and its numbers. `buffers` are found already.
VkResult tell(Card& c, const Program3D& p, VkPipeline pipeline, const std::vector<Buffer3D*>& buffers, const std::vector<uint8_t>& numbers) {
    Layout layout;
    VkResult r = layoutFor(c, static_cast<uint32_t>(buffers.size()), layout);
    if (r != VK_SUCCESS) return r;
    const VkCommandBuffer commands = c.commands[c.turn];
    const uint32_t point = p.works ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    if (!buffers.empty()) {
        // A set of the turn's, from another pool once one is used up.
        Turn& t = c.turns[c.turn];
        VkDescriptorSet set = nullptr;
        for (;;) {
            const bool fresh = t.pool == t.pools.size();
            if (fresh) {
                const uint32_t sets = 256;
                const VkDescriptorPoolSize each{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, sets * 4};
                const VkDescriptorPoolCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, sets, 1, &each};
                VkDescriptorPool pool = nullptr;
                r = c.vk.CreateDescriptorPool(c.device, &info, nullptr, &pool);
                if (r != VK_SUCCESS) return r;
                t.pools.push_back(pool);
            }
            const VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, t.pools[t.pool], 1, &layout.set};
            r = c.vk.AllocateDescriptorSets(c.device, &info, &set);
            if (r == VK_SUCCESS) break;
            if (fresh || (r != VK_ERROR_OUT_OF_POOL_MEMORY && r != VK_ERROR_FRAGMENTED_POOL)) return r;
            t.pool++;
        }
        std::vector<VkDescriptorBufferInfo> places(buffers.size());
        std::vector<VkWriteDescriptorSet> writes(buffers.size());
        for (size_t i = 0; i < buffers.size(); i++) {
            places[i] = {buffers[i]->memory.buffer, 0, buffers[i]->memory.size};
            writes[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, static_cast<uint32_t>(i), 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &places[i], nullptr};
        }
        c.vk.UpdateDescriptorSets(c.device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
        c.vk.CmdBindDescriptorSets(commands, point, layout.layout, 0, 1, &set, 0, nullptr);
    }
    c.vk.CmdBindPipeline(commands, point, pipeline);
    if (!numbers.empty()) c.vk.CmdPushConstants(commands, layout.layout, kStages, 0, static_cast<uint32_t>(numbers.size()), numbers.data());
    return VK_SUCCESS;
}

int64_t resourceOf(VM& vm, Value v, const char* what) {
    if (!v.isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, std::string("expected a ") + what);
    return static_cast<const ObjResource*>(v.as.obj)->id;
}
Program3D& programOf(VM& vm, Value v, bool works) {
    auto found = state().programs.find(resourceOf(vm, v, "program"));
    if (found == state().programs.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the program has been disposed of");
    if (found->second.works != works) throw vm.runtimeError(Thrown::IllegalArgumentException, works ? "the program draws, and does no work" : "the program works, and does not draw");
    return found->second;
}
Buffer3D& bufferOf(VM& vm, Value v) {
    auto found = state().buffers.find(resourceOf(vm, v, "buffer"));
    if (found == state().buffers.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the buffer has been disposed of");
    return found->second;
}
// A program's numbers and buffers, as spaceDraw and spaceRun are given them.
const std::vector<uint8_t>& numbersOf(VM& vm, const Program3D& p, Value v) {
    if (!v.isObjType(ObjType::Bytes) || asBytes(v)->data.size() != p.told) throw vm.runtimeError(Thrown::IllegalArgumentException, "a program is told " + std::to_string(p.told) + " bytes");
    return asBytes(v)->data;
}
std::vector<Buffer3D*> buffersOf(VM& vm, const Program3D& p, Value v) {
    if (!v.isObjType(ObjType::List) || asList(v)->size() != p.buffers.size()) throw vm.runtimeError(Thrown::IllegalArgumentException, "a program is given " + std::to_string(p.buffers.size()) + " buffers");
    std::vector<Buffer3D*> found;
    for (size_t i = 0; i < p.buffers.size(); i++) found.push_back(&bufferOf(vm, vm.listGet(asList(v), i)));
    return found;
}
// What a new program is told: bytes of numbers, and whether it writes in each of its buffers.
void toldOf(VM& vm, Program3D& p, Value told, Value writes) {
    const int64_t bytes = vm.toInt(told, "told");
    if (bytes < 0 || bytes > kPushBytes || bytes % 4 != 0) throw vm.runtimeError(Thrown::IllegalArgumentException, "a program is told up to 128 bytes");
    p.told = static_cast<uint32_t>(bytes);
    if (!writes.isObjType(ObjType::List)) throw vm.runtimeError(Thrown::ClassCastException, "expected a list for the buffers");
    for (size_t i = 0; i < asList(writes)->size(); i++) p.buffers.push_back(vm.listGet(asList(writes), i).truthy());
}
void notWhileDrawing(VM& vm, const char* what) {
    if (state().drawing != nullptr) throw vm.runtimeError(Thrown::IllegalStateException, std::string("a picture is being drawn in 3D: ") + what + " before or after it");
}
void check(VM& vm, const char* what, VkResult r) {
    if (r != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalStateException, said(what, r));
}

// Where in a buffer the card finds how many: so many uints from there.
uint64_t countsAt(VM& vm, const Buffer3D& b, Value v, uint64_t uints) {
    const int64_t at = vm.toInt(v, "at");
    if (at < 0 || at % 4 != 0 || static_cast<uint64_t>(at) + uints * 4 > b.memory.size)
        throw vm.runtimeError(Thrown::IndexOutOfBoundsException, std::to_string(uints) + " uints from byte " + std::to_string(at) + " are not in a buffer of " + std::to_string(b.memory.size));
    return static_cast<uint64_t>(at);
}
// What is told next is a drawing by this program.
void toDraw(VM& vm, Card& c, Program3D& p, const std::vector<Buffer3D*>& buffers, const std::vector<uint8_t>& numbers) {
    VkPipeline pipeline = nullptr;
    check(vm, "making a program", drawingWith(c, p, state().drawing->samples, pipeline));
    goOn(c);
    check(vm, "telling the card", tell(c, p, pipeline, buffers, numbers));  // (what wrote in them was before the gap)
    for (Buffer3D* b : buffers) used(c, *b, false);
}

}  // namespace

void registerFrostfangSpace(VM& vm, ObjClass* lib) {
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        lib->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("frostfang.") + name, minArgs, maxArgs, fn)));
    };

    // spaceCard(): the card 3D is drawn with: its name, the Vulkan it has, and why pictures are copied
    // to OpenGL, null where they are shared; and whether depth() gives the least near of a pixel's samples.
    def("spaceCard", 0, 0, [](VM& vm, int, Value*) -> Value {
        const Card& c = cardOf(vm);
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        list->values().push_back(vm.str(c.name));
        list->values().push_back(vm.str(std::to_string(c.version >> 22 & 0x7F) + "." + std::to_string(c.version >> 12 & 0x3FF) + "." + std::to_string(c.version & 0xFFF)));
        list->values().push_back(c.sharing ? Value::null() : vm.str(c.whyNot));
        list->values().push_back(Value::boolean(c.oneDepth == VK_RESOLVE_MODE_MIN_BIT));
        return Value::object(list);
    });
    // spaceMake(width, height, samples): a picture of so many pixels to draw in 3D, clear: a Surface's
    // handle, and how many samples each pixel has, the most the card has up to those asked for.
    def("spaceMake", 3, 3, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        Renderer& r = jade::drawingRenderer(vm);
        const int64_t w = vm.toInt(args[0], "width"), h = vm.toInt(args[1], "height");
        const int64_t most = r.maxSurfaceSize();
        if (w < 1 || h < 1 || w > most || h > most)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a picture on the graphics card is from 1 to " + std::to_string(most) + " pixels each way, not " +
                                                                        std::to_string(w) + " by " + std::to_string(h));
        if (state().drawing != nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "a picture is being drawn in 3D: another is made before or after it");
        for (auto at = state().spaces.begin(); at != state().spaces.end();) at = at->second.expired() ? state().spaces.erase(at) : std::next(at);
        const int64_t asked = vm.toInt(args[2], "samples");
        uint32_t samples = 1;
        while (samples * 2 <= asked && samples < 64 && (c.limits.framebufferColorSampleCounts & c.limits.framebufferDepthSampleCounts & samples * 2) != 0) samples *= 2;
        std::string error;
        const int surface = makeSpace(c, r, static_cast<int>(w), static_cast<int>(h), samples, error);
        if (surface == 0) throw vm.runtimeError(Thrown::IllegalStateException, error);
        // Clear, as any new picture is.
        step("drawn clear");
        const float none[4] = {0, 0, 0, 0};
        const std::shared_ptr<Space> made = state().spaces[surface].lock();
        VkResult result = begin(c, *made, none);
        state().on = result == VK_SUCCESS;
        if (result == VK_SUCCESS) result = end(c, r, *made, surface);
        if (result != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalStateException, said("drawing", result));
        step("it is made");
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        const Value handle = jade::drawingValue(vm, surface);
        list->values().push_back(handle);
        list->values().push_back(Value::integer(samples));
        return Value::object(list);
    });
    // spaceProgram(vertex, fragment, told, buffers, hides): a program from its two shaders in SPIR-V, "main" in
    // each. What it is told with each drawing is a push constant of so many bytes, up to 128, and as
    // many buffers as there are in the list, in set 0, which it only reads. Whether what it draws
    // hides what is farther off and drawn after it.
    def("spaceProgram", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const ObjBytes& vertex = spirvOf(vm, args[0], "vertex shader");
        const ObjBytes& fragment = spirvOf(vm, args[1], "fragment shader");
        Program3D made;
        toldOf(vm, made, args[2], args[3]);
        made.hides = args[4].truthy();
        made.vertex = vertex.data;
        made.fragment = fragment.data;
        VkPipeline pipeline = nullptr;
        const VkResult r = drawingWith(c, made, VK_SAMPLE_COUNT_1_BIT, pipeline);
        if (r != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalArgumentException, said("making a program of these shaders", r));
        const int64_t id = state().next++;
        state().programs[id] = made;
        return Value::object(vm.alloc<ObjResource>("program", id, &releaseLater));
    });
    // spaceCompute(shader, told, writes, group, shared): the same for work, whether it writes in each
    // of its buffers. `group` is how many a group of it has each way, `shared` the bytes they share.
    def("spaceCompute", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const ObjBytes& work = spirvOf(vm, args[0], "shader");
        Program3D made;
        made.works = true;
        toldOf(vm, made, args[1], args[2]);
        ObjList* group = args[3].isObjType(ObjType::List) ? asList(args[3]) : nullptr;
        if (group == nullptr || group->size() != 3) throw vm.runtimeError(Thrown::ClassCastException, "expected a list for the group");
        uint64_t all = 1;
        for (size_t i = 0; i < 3; i++) {
            const int64_t n = vm.toInt(vm.listGet(group, i), "group");
            all *= static_cast<uint64_t>(n);
            if (n < 1 || n > c.limits.maxComputeWorkGroupSize[i] || all > c.limits.maxComputeWorkGroupInvocations)
                throw vm.runtimeError(Thrown::IllegalArgumentException, "a group of work() has up to " + std::to_string(c.limits.maxComputeWorkGroupInvocations) + " items on this card, and up to " +
                                                                            std::to_string(c.limits.maxComputeWorkGroupSize[i]) + (i == 0 ? " across" : i == 1 ? " down" : " deep"));
        }
        if (vm.toInt(args[4], "shared") > c.limits.maxComputeSharedMemorySize)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a group shares up to " + std::to_string(c.limits.maxComputeSharedMemorySize) + " bytes on this card");
        Layout layout;
        VkResult r = layoutFor(c, static_cast<uint32_t>(made.buffers.size()), layout);
        if (r == VK_SUCCESS) r = makeCompute(c, work.data, layout.layout, made.pipeline);
        if (r != VK_SUCCESS) throw vm.runtimeError(Thrown::IllegalArgumentException, said("making a program of this shader", r));
        const int64_t id = state().next++;
        state().programs[id] = made;
        return Value::object(vm.alloc<ObjResource>("program", id, &releaseLater));
    });
    // spaceBuffer(bytes): so many bytes on the card, all nought.
    def("spaceBuffer", 1, 1, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const int64_t size = vm.toInt(args[0], "bytes");
        if (size < 1 || size > c.limits.maxStorageBufferRange)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a buffer has from 1 to " + std::to_string(c.limits.maxStorageBufferRange) + " bytes on this card, not " + std::to_string(size));
        check(vm, "telling the card", open(c));
        aside(c);
        Buffer3D made;
        check(vm, "making a buffer", makeMemory(c, (static_cast<uint64_t>(size) + 3) / 4 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, made.memory));
        c.vk.CmdFillBuffer(c.commands[c.turn], made.memory.buffer, 0, made.memory.size, 0);
        used(c, made, true);
        const int64_t id = state().next++;
        state().buffers[id] = made;
        check(vm, "telling the card", getOn(c, made.memory.size));  // (so that those let go of are free soon)
        return Value::object(vm.alloc<ObjResource>("buffer", id, &releaseLater));
    });
    // spaceWrite(buffer, at, bytes): puts bytes in it, after all the card has been told before.
    def("spaceWrite", 3, 3, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        Buffer3D& b = bufferOf(vm, args[0]);
        const int64_t at = vm.toInt(args[1], "at");
        if (!args[2].isObjType(ObjType::Bytes)) throw vm.runtimeError(Thrown::ClassCastException, "expected Bytes");
        const std::vector<uint8_t>& bytes = asBytes(args[2])->data;
        if (at < 0 || static_cast<uint64_t>(at) > b.memory.size || bytes.size() > b.memory.size - static_cast<uint64_t>(at))
            throw vm.runtimeError(Thrown::IndexOutOfBoundsException, std::to_string(bytes.size()) + " bytes from " + std::to_string(at) + " do not fit in a buffer of " + std::to_string(b.memory.size));
        if (bytes.empty()) return Value::null();
        check(vm, "telling the card", open(c));
        aside(c);
        VkBuffer from = nullptr;
        VkBufferCopy copy{0, static_cast<uint64_t>(at), bytes.size()};
        check(vm, "taking bytes to the card", takeAlong(c, bytes.data(), bytes.size(), from, copy.srcOffset));
        use(c, b, true);
        c.vk.CmdCopyBuffer(c.commands[c.turn], from, b.memory.buffer, 1, &copy);
        used(c, b, true);
        check(vm, "telling the card", getOn(c, bytes.size()));
        return Value::null();
    });
    // spaceRead(buffer, at, count): the bytes there once all the card has been told is done, waited for.
    def("spaceRead", 3, 3, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        Buffer3D& b = bufferOf(vm, args[0]);
        const int64_t at = vm.toInt(args[1], "at"), count = vm.toInt(args[2], "count");
        if (at < 0 || count < 0 || static_cast<uint64_t>(at) > b.memory.size || static_cast<uint64_t>(count) > b.memory.size - static_cast<uint64_t>(at))
            throw vm.runtimeError(Thrown::IndexOutOfBoundsException, std::to_string(count) + " bytes from " + std::to_string(at) + " are not in a buffer of " + std::to_string(b.memory.size));
        const uint64_t bytes = static_cast<uint64_t>(count);
        if (bytes > 0) {
            notWhileDrawing(vm, "a buffer is read");
            if (bytes > c.back.size) {  // nothing is on its way there: each read is waited for
                destroy(c, c.back);
                c.back = {};
                check(vm, "making room for what is read", makeMemory(c, std::max<uint64_t>(bytes, 1 << 16), VK_BUFFER_USAGE_TRANSFER_DST_BIT, true, c.back));
            }
            check(vm, "telling the card", open(c));
            use(c, b, false);
            const VkBufferCopy copy{static_cast<uint64_t>(at), 0, bytes};
            c.vk.CmdCopyBuffer(c.commands[c.turn], b.memory.buffer, c.back.buffer, 1, &copy);
            used(c, b, false);
            const VkMemoryBarrier toRead{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT};
            c.vk.CmdPipelineBarrier(c.commands[c.turn], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &toRead, 0, nullptr, 0, nullptr);
            const VkFence fence = c.done[c.turn];
            check(vm, "telling the card", submitted(c));
            check(vm, "waiting for the card", c.vk.WaitForFences(c.device, 1, &fence, 1, kLongest));
        }
        ObjBytes* made = vm.alloc<ObjBytes>();
        made->data.assign(c.back.mapped, c.back.mapped + bytes);
        return Value::object(made);
    });
    // spaceRun(program, across, down, deep, numbers, buffers): so many groups of work, told these.
    def("spaceRun", 6, 6, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const Program3D& p = programOf(vm, args[0], true);
        uint32_t groups[3];
        for (int i = 0; i < 3; i++) {
            const int64_t n = vm.toInt(args[1 + i], "groups");
            if (n < 0 || n > c.limits.maxComputeWorkGroupCount[i])
                throw vm.runtimeError(Thrown::IllegalArgumentException, "work is done by 0 to " + std::to_string(c.limits.maxComputeWorkGroupCount[i]) + " groups each way on this card, not " + std::to_string(n));
            groups[i] = static_cast<uint32_t>(n);
        }
        const std::vector<uint8_t>& numbers = numbersOf(vm, p, args[4]);
        const std::vector<Buffer3D*> buffers = buffersOf(vm, p, args[5]);
        check(vm, "telling the card", open(c));
        aside(c);
        for (size_t i = 0; i < buffers.size(); i++) use(c, *buffers[i], p.buffers[i]);
        check(vm, "telling the card", tell(c, p, p.pipeline, buffers, numbers));
        c.vk.CmdDispatch(c.commands[c.turn], groups[0], groups[1], groups[2]);
        for (size_t i = 0; i < buffers.size(); i++) used(c, *buffers[i], p.buffers[i]);
        check(vm, "telling the card", getOn(c, 0));
        return Value::null();
    });
    // spaceRunFrom(program, counts, at, numbers, buffers): as many groups each way as three uints of a buffer say.
    def("spaceRunFrom", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const Program3D& p = programOf(vm, args[0], true);
        Buffer3D& counts = bufferOf(vm, args[1]);
        const uint64_t at = countsAt(vm, counts, args[2], 3);
        const std::vector<uint8_t>& numbers = numbersOf(vm, p, args[3]);
        const std::vector<Buffer3D*> buffers = buffersOf(vm, p, args[4]);
        for (size_t i = 0; i < buffers.size(); i++)
            if (buffers[i] == &counts && p.buffers[i]) throw vm.runtimeError(Thrown::IllegalArgumentException, "the work writes in the buffer that says how much there is of it");
        check(vm, "telling the card", open(c));
        aside(c);
        use(c, counts, false);
        for (size_t i = 0; i < buffers.size(); i++) use(c, *buffers[i], p.buffers[i]);
        check(vm, "telling the card", tell(c, p, p.pipeline, buffers, numbers));
        c.vk.CmdDispatchIndirect(c.commands[c.turn], counts.memory.buffer, at);
        used(c, counts, false);
        for (size_t i = 0; i < buffers.size(); i++) used(c, *buffers[i], p.buffers[i]);
        check(vm, "telling the card", getOn(c, 0));
        return Value::null();
    });
    // spaceRelease(program or buffer): lets go of it now.
    def("spaceRelease", 1, 1, [](VM& vm, int, Value* args) -> Value {
        cardOf(vm);
        letGo(state(), resourceOf(vm, args[0], "program or a buffer"));
        return Value::null();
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
        c.turns[c.turn].pictured = true;
        s.on = true;
        s.drawingSurface = surface;
        return Value::null();
    });
    // spaceDraw(program, vertices, instances, numbers, buffers): triangles of so many corners, told these.
    def("spaceDraw", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        State& s = state();
        if (s.drawing == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "no picture is being drawn in 3D");
        Program3D& p = programOf(vm, args[0], false);
        const int32_t vertices = vm.toInt32(args[1], "vertices"), instances = vm.toInt32(args[2], "instances");
        if (vertices < 0 || instances < 0) throw vm.runtimeError(Thrown::IllegalArgumentException, "a count of what to draw is below zero");
        const std::vector<uint8_t>& numbers = numbersOf(vm, p, args[3]);
        const std::vector<Buffer3D*> buffers = buffersOf(vm, p, args[4]);
        toDraw(vm, c, p, buffers, numbers);
        c.vk.CmdDraw(c.commands[c.turn], static_cast<uint32_t>(vertices), static_cast<uint32_t>(instances), 0, 0);
        return Value::null();
    });
    // spaceDrawFrom(program, counts, at, numbers, buffers): as many corners and instances as two uints of
    // a buffer say, and two more after them that are nought.
    def("spaceDrawFrom", 5, 5, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        if (state().drawing == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "no picture is being drawn in 3D");
        Program3D& p = programOf(vm, args[0], false);
        Buffer3D& counts = bufferOf(vm, args[1]);
        const uint64_t at = countsAt(vm, counts, args[2], 4);
        const std::vector<uint8_t>& numbers = numbersOf(vm, p, args[3]);
        const std::vector<Buffer3D*> buffers = buffersOf(vm, p, args[4]);
        toDraw(vm, c, p, buffers, numbers);
        used(c, counts, false);
        c.vk.CmdDrawIndirect(c.commands[c.turn], counts.memory.buffer, at, 1, 16);
        return Value::null();
    });
    // spaceDepth(buffer): how near each pixel is as the picture has been drawn so far, a float each, row
    // by row from the top, put in a buffer.
    def("spaceDepth", 1, 1, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        if (state().drawing == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "no picture is being drawn in 3D");
        const Space& s = *state().drawing;
        Buffer3D& b = bufferOf(vm, args[0]);
        const uint64_t bytes = static_cast<uint64_t>(s.width) * static_cast<uint64_t>(s.height) * 4;
        if (b.memory.size < bytes)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "how near " + std::to_string(s.width) + " by " + std::to_string(s.height) + " pixels are takes " + std::to_string(bytes) +
                                                                        " bytes, and the buffer has " + std::to_string(b.memory.size));
        aside(c);
        if (s.samples > 1) bring(c, s, Together::Depths);
        use(c, b, true);
        change(c, s.depth.image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
        copy.imageExtent = {static_cast<uint32_t>(s.width), static_cast<uint32_t>(s.height), 1};
        c.vk.CmdCopyImageToBuffer(c.commands[c.turn], s.depth.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b.memory.buffer, 1, &copy);
        change(c, s.depth.image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        used(c, b, true);
        return Value::null();
    });
    // spaceClock(name): what is told from here on, to the spaceClocked given what this gives, is timed.
    // -1 where the card has no clock, or has been asked too often since a picture's end.
    def("spaceClock", 0, 0, [](VM& vm, int, Value*) -> Value {
        Card& c = cardOf(vm);
        check(vm, "telling the card", open(c));
        if (!c.clock || c.turns[c.turn].stamped + 3 > kStamps) return Value::integer(-1);
        return Value::integer(static_cast<int64_t>(c.turned * kStamps + stamp(c)));
    });
    def("spaceClocked", 2, 2, [](VM& vm, int, Value* args) -> Value {
        Card& c = cardOf(vm);
        const int64_t from = vm.toInt(args[1], "from");
        const std::string& name = vm.toStr(args[0], "name");
        // (Begun before the last picture's end, which sent it: not timed.)
        if (from < 0 || !c.open || static_cast<uint64_t>(from) / kStamps != c.turned || c.turns[c.turn].stamped + 2 > kStamps) return Value::null();
        c.turns[c.turn].timed.push_back({name, static_cast<uint32_t>(from % kStamps), stamp(c)});
        return Value::null();
    });
    // spaceTimes(): each name and its milliseconds, one after another, of the last that are done.
    def("spaceTimes", 0, 0, [](VM& vm, int, Value*) -> Value {
        const Card& c = cardOf(vm);
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const auto& [name, ms] : c.times) {
            list->values().push_back(vm.str(name));
            list->values().push_back(Value::number(ms));
        }
        return Value::object(list);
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
