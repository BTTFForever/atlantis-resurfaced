#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#include "vulkan.h"
#include "carvings.h"
#include <cmath>
#include <windows.h>
#include <vulkan/vulkan.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include "scene.vert.h"
#include "scene.frag.h"
#include "screen.vert.h"
#include "screen.frag.h"

namespace gfx {
namespace {
#define GLOBAL_FNS(X) X(vkCreateInstance) X(vkEnumerateInstanceLayerProperties) X(vkEnumerateInstanceVersion)
#define INSTANCE_FNS(X) X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceFeatures2) X(vkCreateDevice) X(vkGetDeviceProcAddr) X(vkCreateWin32SurfaceKHR) \
    X(vkDestroySurfaceKHR) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfacePresentModesKHR) X(vkEnumerateDeviceExtensionProperties)
#define DEVICE_FNS(X) X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkDeviceWaitIdle) X(vkCreateImage) X(vkDestroyImage) X(vkCreateImageView) X(vkDestroyImageView) \
    X(vkGetImageMemoryRequirements) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkBindImageMemory) X(vkBindBufferMemory) X(vkMapMemory) \
    X(vkCreateBuffer) X(vkDestroyBuffer) X(vkCreateSampler) X(vkDestroySampler) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateDescriptorSetLayout) \
    X(vkDestroyDescriptorSetLayout) X(vkCreateDescriptorPool) X(vkDestroyDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) \
    X(vkDestroyPipelineLayout) X(vkCreateGraphicsPipelines) X(vkDestroyPipeline) X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) \
    X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCreateFence) X(vkDestroyFence) X(vkWaitForFences) X(vkResetFences) X(vkCreateSemaphore) X(vkDestroySemaphore) \
    X(vkQueueSubmit2) X(vkQueueWaitIdle) X(vkCmdPipelineBarrier2) X(vkCmdCopyBufferToImage) X(vkCmdCopyImage) X(vkCmdCopyImageToBuffer) X(vkCmdBeginRendering) X(vkCmdEndRendering) \
    X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdBindVertexBuffers) X(vkCmdPushConstants) X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdSetDepthTestEnable) X(vkCmdSetDepthWriteEnable) X(vkCmdDraw) \
    X(vkCmdBlitImage) X(vkCreateQueryPool) X(vkDestroyQueryPool) X(vkGetQueryPoolResults) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp2)
#define SWAP_FNS(X) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)
#define DECLARE(n) PFN_##n n;
GLOBAL_FNS(DECLARE) INSTANCE_FNS(DECLARE) DEVICE_FNS(DECLARE) SWAP_FNS(DECLARE)
PFN_vkGetInstanceProcAddr get_instance_proc;

void check(VkResult r, const char* what) { if (r < 0) throw std::runtime_error(std::string(what) + " failed (" + std::to_string(int(r)) + ")"); }

struct Image { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; int w = 0, h = 0; };
struct Buffer { VkBuffer buffer{}; VkDeviceMemory memory{}; uint8_t* at = nullptr; size_t size = 0, used = 0; };
struct Frame { VkCommandBuffer cmd{}; bool timed = false; VkFence done{}; VkSemaphore acquired{}; Buffer vertices, staging; };
struct ScenePush { float to_clip[2], nudge[2], side, above; };
struct ScreenPush { float area[4]; int32_t kind; uint32_t tint; float strip = 0, shape = 0, as = 0; };       // strip to as: the sides of a menu

class Impl final : public Vulkan {
public:
    explicit Impl(const Settings& s) : set(s) { set.scale = std::clamp(set.scale, 0, 16); start(); }
    ~Impl() override { stop(); }
    void source(const uint16_t* p) override { store_pixels = p; }
    const Stats& stats() const override { return st; }
    const char* card() const override { return props.deviceName; }

    void draw(const Vertex* v, int count, const Box& clip, bool subtract) override {
        open(); if (!dirty.empty()) send_textures();
        Frame& f = frames[current]; const size_t bytes = sizeof(Vertex) * count;
        if (f.vertices.used + bytes > f.vertices.size) { submit(false); open(); }
        Frame& g = frames[current];
        const uint32_t deep = v->flags & (DepthTest | DepthWrite);
        if (batch_count && (batch_subtract != subtract || batch_deep != deep || std::memcmp(&batch_clip, &clip, sizeof clip))) flush_batch();
        if (!batch_count) { batch_first = int(g.vertices.used / sizeof(Vertex)); batch_clip = clip; batch_subtract = subtract; batch_deep = deep; }
        std::memcpy(g.vertices.at + g.vertices.used, v, bytes); g.vertices.used += bytes; batch_count += count; st.triangles += count / 3;
    }

    void new_depth() override { if (depth_used) { open(); end_pass(); depth_used = false; } }

    void textures(const Box& b) override {
        if (b.w <= 0 || b.h <= 0) return;
        open(); flush_batch();                          // what was drawn so far used the old textures
        for (const Box& d : dirty) if (b.x >= d.x && b.y >= d.y && b.x + b.w <= d.x + d.w && b.y + b.h <= d.y + d.h) return;
        dirty.push_back(b); if (dirty.size() > 200) dirty.assign(1, {0, 0, 1024, 512});
    }

    void show_store(const Box& a) override {
        open(); send_textures(); begin_pass();
        for (int k = 0; k < 2; ++k) {                   // the two buffers don't lie side by side in a higher picture
            const Box b{a.x, std::max(a.y, k * 256), a.w, std::min(a.y + a.h, k * 256 + 256) - std::max(a.y, k * 256)}; if (b.h <= 0) continue;
            const Box p = pixels(b, view_side); quad(to_screen, b, 2, {float(p.x), float(p.y), float(p.w), float(p.h), 0, 1});
        }
    }

    void width(float side, float above, float lines, bool wide) override {
        const bool other = side != view_side || above != view_above || lines != view_lines; last_wide = wide; if (!other) return;
        const float was = view_side, was_above = view_above; view_side = side; view_above = above; view_lines = lines; if (was != side || was_above != above) resize(wanted(), was, was_above);
    }
    void wall(float bright) override { wall_bright = bright; }
    void stone(int y) override { stone_now(y); }
    void keep(const Box& a) override { aside_side = view_side; aside_above = view_above; open(); end_pass(); copy_image(screen, aside, a, a.x, 0); }
    void copy(const Box& a, int x, int y) override { open(); end_pass(); copy_image(screen, screen, a, x, y); }
    void kept(int x, int y, uint32_t tint) override {
        open(); flush_batch(); begin_pass();
        const float high = 240 + 2 * view_above; const int zoom = int(4096 * std::min({1.f, (512 + 2 * aside_side) / (512 + 2 * view_side), (240 + 2 * aside_above) / high}));      // the picture was made wider since: enlarged to fill it
        quad(to_screen, {zoom, 0, 512, 256}, 3, {float(int(x * size.sx + 0.5f)), float(y >= 256 ? size.half : 0), float(aside.w), float(aside.h), 0, 1}, tint, nullptr, (120 + view_above) / (256 + 2 * view_above));
    }

    void picture(const Box& area, bool rgb24, bool on) override {
        open(); flush_batch(); send_textures(); end_pass(); last = area; last_kind = rgb24 ? 1 : 0; last_on = on; if (silent) return; ++st.pictures;
        submit(true); gauge();
        const Size w = wanted(); if (w == size) { still = 0; return; }
        still = w == next ? still + 1 : 0; next = w; if (still >= 2) { resize(w, view_side, view_above); still = 0; }     // the same for three pictures: not at every step while a window is dragged
    }
    void sync(int how, bool variable) override { set.sync = how; set.variable = variable; swap_stale = true; }
    void stretch(bool on) override { set.stretched = on; }
    void quiet(bool on) override { silent = on; }
    void smoothing(int level) override { set.smoothing = level; lowered = 0; }

    bool grab(int w, int h, std::vector<uint8_t>& rgba, bool fill) override {
        if (last.w <= 0) return false;
        open(); end_pass(); send_textures(); end_pass();
        Image t = make_image(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        Buffer b = make_buffer(size_t(w) * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
        VkCommandBuffer c = frames[current].cmd; layout(c, t.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); everything(c);
        begin(c, t.view, w, h, true); if (last_on) shown(to_screen, w, h, fill); vkCmdEndRendering(c); everything(c);
        VkBufferImageCopy r{}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {uint32_t(w), uint32_t(h), 1};
        vkCmdCopyImageToBuffer(c, t.image, VK_IMAGE_LAYOUT_GENERAL, b.buffer, 1, &r); everything(c);
        submit(false); vkDeviceWaitIdle(device);
        rgba.assign(b.at, b.at + size_t(w) * h * 4); drop(t); drop(b); return true;
    }

private:
    Settings set; Stats st; const uint16_t* store_pixels = nullptr; HMODULE dll = nullptr;
    VkInstance instance{}; VkDebugUtilsMessengerEXT messenger{}; VkPhysicalDevice gpu{}; VkPhysicalDeviceProperties props{}; VkPhysicalDeviceMemoryProperties memory{};
    VkDevice device{}; VkQueue queue{}; uint32_t family = 0; VkSurfaceKHR surface{}; VkCommandPool pool{};
    Image store, screen, aside, depth, stones, carved; bool depth_used = false; uint32_t batch_deep = 0; VkSampler sampler{}, nearest{}; VkDescriptorSetLayout set_layout{}; VkDescriptorPool set_pool{}; VkDescriptorSet descriptors{};
    VkPipelineLayout pipe_layout{}; VkPipeline scene{}, scene_subtract{}, in_screen{}, to_screen{}, to_window{};      // in_screen: as to_screen, among the shapes
    Frame frames[2]; int current = 0; bool recording = false, in_pass = false;
    std::vector<Box> dirty; int batch_first = 0, batch_count = 0; Box batch_clip{}; bool batch_subtract = false;
    Box last{}; int last_kind = 0; bool last_on = true, last_wide = false, silent = false; float view_side = 0, aside_side = 0, view_above = 0, aside_above = 0, view_lines = 240, wall_bright = -1; bool has_stone = false, has_carved = false;    // aside_side: the sides of the picture put aside
    // The drawing's size: sx and sy pixels for each console unit, so that the picture fits the window exactly (times the smoothing's factor).
    struct Size { float sx = 0, sy = 0; int w = 0, half = 0, top = 0; bool operator==(const Size&) const = default; };     // w: with the sides; half: the height of one of the two screen buffers; top: what lies above the console's first line in it
    Size size, next; int still = 0, lowered = 0, slow = 0, fast = 0; VkQueryPool clocks{}; double gpu_ms = 0; unsigned timed = 0; std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
    VkSwapchainKHR swap{}; VkFormat swap_format = VK_FORMAT_B8G8R8A8_UNORM; VkExtent2D swap_size{}; bool swap_stale = true;
    std::vector<VkImage> swap_images; std::vector<VkImageView> swap_views; std::vector<VkSemaphore> swap_ready;

    static VkBool32 VKAPI_CALL message(VkDebugUtilsMessageSeverityFlagBitsEXT, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* d, void* me) {
        if (++static_cast<Impl*>(me)->st.problems <= 20) std::fprintf(stderr, "[vulkan] %s\n", d->pMessage);
        return VK_FALSE;
    }

    // Small helpers
    uint32_t memory_type(uint32_t bits, VkMemoryPropertyFlags want) {
        for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) if (bits >> i & 1 && (memory.memoryTypes[i].propertyFlags & want) == want) return i;
        throw std::runtime_error("no suitable graphics memory");
    }
    VkDeviceMemory allocate(const VkMemoryRequirements& r, VkMemoryPropertyFlags want) {
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, r.size, memory_type(r.memoryTypeBits, want)};
        VkDeviceMemory m{}; check(vkAllocateMemory(device, &a, nullptr, &m), "vkAllocateMemory"); return m;
    }
    Image make_image(int w, int h, VkFormat format, VkImageUsageFlags usage) {
        Image i; i.w = w; i.h = h; VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; c.imageType = VK_IMAGE_TYPE_2D; c.format = format;
        c.extent = {uint32_t(w), uint32_t(h), 1}; c.mipLevels = c.arrayLayers = 1; c.samples = VK_SAMPLE_COUNT_1_BIT; c.usage = usage;
        check(vkCreateImage(device, &c, nullptr, &i.image), "vkCreateImage");
        VkMemoryRequirements r; vkGetImageMemoryRequirements(device, i.image, &r); i.memory = allocate(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkBindImageMemory(device, i.image, i.memory, 0), "vkBindImageMemory"); i.view = view_of(i.image, format, format == Deep ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT); return i;
    }
    static constexpr VkFormat Deep = VK_FORMAT_D32_SFLOAT;
    VkImageView view_of(VkImage image, VkFormat format, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; v.image = image; v.viewType = VK_IMAGE_VIEW_TYPE_2D; v.format = format;
        v.subresourceRange = {aspect, 0, 1, 0, 1}; VkImageView r{}; check(vkCreateImageView(device, &v, nullptr, &r), "vkCreateImageView"); return r;
    }
    Buffer make_buffer(size_t size, VkBufferUsageFlags usage, bool read_back = false) {
        Buffer b; b.size = size; VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; c.size = size; c.usage = usage;
        check(vkCreateBuffer(device, &c, nullptr, &b.buffer), "vkCreateBuffer"); VkMemoryRequirements r; vkGetBufferMemoryRequirements(device, b.buffer, &r);
        const VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (read_back) try { b.memory = allocate(r, host | VK_MEMORY_PROPERTY_HOST_CACHED_BIT); } catch (const std::runtime_error&) {}
        if (!b.memory) b.memory = allocate(r, host);
        check(vkBindBufferMemory(device, b.buffer, b.memory, 0), "vkBindBufferMemory");
        void* p; check(vkMapMemory(device, b.memory, 0, VK_WHOLE_SIZE, 0, &p), "vkMapMemory"); b.at = static_cast<uint8_t*>(p); return b;
    }
    void drop(Image& i) { vkDestroyImageView(device, i.view, nullptr); vkDestroyImage(device, i.image, nullptr); vkFreeMemory(device, i.memory, nullptr); i = {}; }
    void drop(Buffer& b) { vkDestroyBuffer(device, b.buffer, nullptr); vkFreeMemory(device, b.memory, nullptr); b = {}; }

    void barrier(VkCommandBuffer c, const VkMemoryBarrier2* m, const VkImageMemoryBarrier2* i) {
        VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; if (m) { d.memoryBarrierCount = 1; d.pMemoryBarriers = m; }
        if (i) { d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = i; } vkCmdPipelineBarrier2(c, &d);
    }
    void everything(VkCommandBuffer c) {                // a handful per picture, so no finer sorting is needed
        VkMemoryBarrier2 m{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, nullptr, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT}; barrier(c, &m, nullptr);
    }
    void layout(VkCommandBuffer c, VkImage image, VkImageLayout from, VkImageLayout to, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT) {
        VkImageMemoryBarrier2 i{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; i.srcStageMask = i.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        i.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; i.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT; i.oldLayout = from; i.newLayout = to;
        i.srcQueueFamilyIndex = i.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; i.image = image; i.subresourceRange = {aspect, 0, 1, 0, 1};
        barrier(c, nullptr, &i);
    }

    // Recording
    void open() {
        if (recording) return;
        Frame& f = frames[current]; const auto t0 = std::chrono::steady_clock::now();
        check(vkWaitForFences(device, 1, &f.done, VK_TRUE, UINT64_MAX), "vkWaitForFences");
        st.wait_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        f.vertices.used = f.staging.used = 0; const uint32_t clock = uint32_t(current * 2);
        if (f.timed) { uint64_t t[2]; f.timed = false; if (vkGetQueryPoolResults(device, clocks, clock, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS && t[1] > t[0]) gpu_ms += double(t[1] - t[0]) * props.limits.timestampPeriod / 1e6 * (st.pictures < set.slower_for ? set.slower : 1); }
        VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(f.cmd, &b), "vkBeginCommandBuffer"); recording = true; everything(f.cmd);
        if (clocks) { vkCmdResetQueryPool(f.cmd, clocks, clock, 2); vkCmdWriteTimestamp2(f.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, clocks, clock); }
        vkCmdBindDescriptorSets(f.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_layout, 0, 1, &descriptors, 0, nullptr);
        const VkDeviceSize zero = 0; vkCmdBindVertexBuffers(f.cmd, 0, 1, &f.vertices.buffer, &zero);
    }
    void begin(VkCommandBuffer c, VkImageView view, int w, int h, bool clear, bool with_depth = false) {
        VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; a.imageView = view; a.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        a.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD; a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo r{VK_STRUCTURE_TYPE_RENDERING_INFO}; r.renderArea.extent = {uint32_t(w), uint32_t(h)}; r.layerCount = 1; r.colorAttachmentCount = 1; r.pColorAttachments = &a;
        VkRenderingAttachmentInfo d{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; d.imageView = depth.view; d.imageLayout = VK_IMAGE_LAYOUT_GENERAL; d.loadOp = depth_used ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR; d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;      // cleared to 0: endlessly far
        if (with_depth) { r.pDepthAttachment = &d; depth_used = true; }
        vkCmdBeginRendering(c, &r);
    }
    void begin_pass() { if (!in_pass) { begin(frames[current].cmd, screen.view, screen.w, screen.h, false, true); in_pass = true; } }
    void end_pass() { flush_batch(); if (in_pass) { vkCmdEndRendering(frames[current].cmd); in_pass = false; everything(frames[current].cmd); } }
    void flush_batch() {
        if (!batch_count) return;
        begin_pass(); VkCommandBuffer c = frames[current].cmd; const float wide = 512 + 2 * view_side, above = size.top / size.sy, high = 512 + 2 * above;
        const VkViewport v{0, float(second(batch_clip) ? size.half - 256 * size.sy : 0), float(screen.w), high * size.sy, 0, 1}; vkCmdSetViewport(c, 0, 1, &v);     // the second buffer starts on a whole pixel too
        const Box b = pixels(batch_clip, view_side); const VkRect2D r{{b.x, b.y}, {uint32_t(b.w), uint32_t(b.h)}}; vkCmdSetScissor(c, 0, 1, &r);
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, batch_subtract ? scene_subtract : scene); vkCmdSetDepthTestEnable(c, batch_deep & DepthTest ? VK_TRUE : VK_FALSE); vkCmdSetDepthWriteEnable(c, batch_deep & DepthWrite ? VK_TRUE : VK_FALSE);
        const ScenePush p{{2.0f / wide, 2.0f / high}, {0.5f / size.sx, 0.5f / size.sy}, view_side, above};   // the console tests the corner of a pixel, graphics cards its middle
        vkCmdPushConstants(c, pipe_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p);
        vkCmdDraw(c, batch_count, 1, batch_first, 0); batch_count = 0; ++st.batches;
    }
    // Sizes and places
    static bool second(const Box& a) { return a.in >= 0 ? a.in == 1 : a.y >= 256; }
    int row(int y) const { return size.top + (y >= 256 ? size.half + int((y - 256) * size.sy + 0.5f) : int(std::max(y, 0) * size.sy + 0.5f)); }
    Box rows(Box a) const {                             // a whole screen buffer: with what lies above and below
        if (size.top && a.in < 0 && a.x <= 0 && a.x + a.w >= 512 && (a.y == 0 || a.y == 256) && a.h >= 240 && a.h <= 256) { const int more = int(view_above + 0.999f); a.in = a.y / 256; a.y = -more; a.h += 2 * more; } return a;
    }
    Box pixels(const Box& a, float side) const {        // console units to pixels of the screen picture; the console's full width stands for all of ours
        const bool all = a.x <= 0 && a.x + a.w >= 512; const auto col = [&](int x) { return std::clamp(int((x + side) * size.sx + 0.5f), 0, size.w); };
        const int x0 = all ? 0 : col(a.x), x1 = all ? size.w : col(a.x + a.w);
        if (a.in >= 0) { const auto line = [&](int y) { return a.in * size.half + std::clamp(size.top + int(std::floor(y * size.sy + 0.5f)), 0, size.half); }; const int from = line(a.y); return {x0, from, std::max(x1 - x0, 0), std::max(line(a.y + a.h) - from, 0)}; }
        const int y0 = std::clamp(row(a.y), 0, size.half * 2), y1 = std::clamp(a.y < 256 && a.y + a.h == 256 ? size.half - size.top : row(a.y + a.h), y0, size.half * 2); return {x0, y0, std::max(x1 - x0, 0), y1 - y0};
    }
    float taller() const { return last_wide ? 1 + 2 * view_above / view_lines : 1; }
    float shape(bool wide) const { return 4.0f / 3 * (512 + 2 * (wide ? view_side : 0)) / 512 / taller(); }
    static void fit(float shape, float& w, float& h) { if (w > h * shape + 1) w = float(int(h * shape + 0.5f)); else if (w < h * shape - 1) h = float(int(w / shape + 0.5f)); }
    static constexpr float Factors[6] = {2, 1.41421f, 1, 1, 0.75f, 0.5f};      // 4x, 2x, FXAA, off, and two for cards that are still too slow
    int level() const { return std::min(std::clamp(3 - set.smoothing, 0, 3) + lowered, 5); }
    Size wanted() const {
        const float k = Factors[level()], units = 512 + 2 * view_side, most = float(props.limits.maxImageDimension2D); float w = float(set.wide), h = float(set.high);
        if (!set.scale && !(w > 0 && h > 0)) { RECT r{}; if (set.window) GetClientRect(static_cast<HWND>(set.window), &r); w = float(r.right); h = float(r.bottom); if ((w < 1 || h < 1) && size.w) return size; }    // minimised: as it was
        Size s; if (set.scale) { s.sx = s.sy = set.scale * k; }
        else { fit(shape(last_wide || set.stretched), w, h); s.sx = float(int(w * k + 0.5f)) / (last_wide ? units : 512); s.sy = float(int(h * k + 0.5f)) / 240 / taller(); }
        s.sx = std::clamp(s.sx, 1.0f, most / units - 0.01f); s.sy = std::clamp(s.sy, 1.0f, most / (516 + 4 * view_above) - 0.01f);
        s.w = int(units * s.sx + 0.5f); s.top = int(view_above * s.sy + 0.5f); s.half = int(256 * s.sy + 0.5f) + 2 * s.top; return s;
    }
    void resize(const Size& s, float was, float was_above) {             // was: the sides of the pictures there are; what they show stays (a pause screen, while the window changes)
        open(); end_pass(); Image a = make_screen(s.w, s.half * 2), b = make_screen(s.w, s.half), deep = make_depth(s); VkCommandBuffer c = frames[current].cmd; const float m = std::min(was, view_side), n = std::min(was_above, view_above);
        for (const Image& i : {a, b}) { layout(c, i.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); begin(c, i.view, i.w, i.h, true); vkCmdEndRendering(c); }
        everything(c); auto part = [&](VkOffset3D (&o)[2], const Size& z, float side, float above, int k) { o[0] = {std::clamp(int((side - m) * z.sx + 0.5f), 0, z.w - 1), k * z.half + std::max(int((above - n) * z.sy + 0.5f), 0), 0}; o[1] = {std::clamp(int((side + 512 + m) * z.sx + 0.5f), o[0].x + 1, z.w), std::min(k * z.half + int((above + 256 + n) * z.sy + 0.5f), (k + 1) * z.half), 1}; };
        for (int k = 0; k < 3; ++k) {                   // the picture put aside, then the two buffers
            VkImageBlit r{}; r.srcSubresource = r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; part(r.srcOffsets, size, was, was_above, k / 2); part(r.dstOffsets, s, view_side, view_above, k / 2);
            vkCmdBlitImage(c, k ? screen.image : aside.image, VK_IMAGE_LAYOUT_GENERAL, k ? a.image : b.image, VK_IMAGE_LAYOUT_GENERAL, 1, &r, VK_FILTER_LINEAR);
        }
        everything(c); submit(false); check(vkQueueWaitIdle(queue), "vkQueueWaitIdle"); drop(screen); drop(aside); drop(depth); depth = deep; depth_used = false; screen = a; aside = b; size = s; aside_side = std::min(aside_side, view_side); aside_above = std::min(aside_above, view_above); bind_images();
        if (set.window) { std::fprintf(stderr, "[vulkan] drawing at %d x %d for each picture (%s)\n", s.w, int((240 + 2 * view_above) * s.sy + 0.5f), Names[level()]); }
    }
    static constexpr const char* Names[6] = {"anti-aliasing 4x", "anti-aliasing 2x", "FXAA", "no anti-aliasing", "three quarters of the size", "half the size"};
    // A graphics card that can't keep up gets less to do, and more again when there is plenty of room. The player's setting is the most it gets.
    void gauge() {
        if (++timed < 60) return;
        const auto now = std::chrono::steady_clock::now(); const double all = std::chrono::duration<double, std::milli>(now - since).count(), busy = gpu_ms / std::max(all, 1.0);
        st.gpu_ms = gpu_ms / timed; since = now; gpu_ms = 0; timed = 0; slow = busy > 0.9 ? slow + 1 : 0; fast = busy < 0.2 ? fast + 1 : 0; const int before = lowered;
        if (slow >= 2 && level() < 5) ++lowered; else if (fast >= 5 && lowered) --lowered;
        if (lowered != before) { slow = fast = 0; if (level() >= 1) std::fprintf(stderr, "[vulkan] the graphics card is busy %d%% of the time: now %s\n", int(busy * 100), Names[level()]); }
    }
    void copy_image(const Image& from, const Image& to, const Box& a, int x, int y) {
        VkCommandBuffer c = frames[current].cmd; const Box p = pixels(rows(a), view_side), q = pixels(rows({x, y, a.w, a.h}), view_side); VkImageCopy r{}; r.srcSubresource = r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        const int w = std::min(p.w, q.w), h = std::min({p.h, q.h, to.h - q.y}); if (w <= 0 || h <= 0) return;
        r.srcOffset = {p.x, p.y, 0}; r.dstOffset = {q.x, q.y, 0}; r.extent = {uint32_t(w), uint32_t(h), 1};
        vkCmdCopyImage(c, from.image, VK_IMAGE_LAYOUT_GENERAL, to.image, VK_IMAGE_LAYOUT_GENERAL, 1, &r); everything(c);
    }
    // Round a menu page stands a wall of the menu's own stone doors: a picture of them, taken while they are shut, is kept for it (nothing before that: black).
    static constexpr int StoneWide = 1024, StoneHigh = 768;
    bool take_carvings() {
        if (!carvings.there.load(std::memory_order_acquire)) return false;
        const size_t bytes = sizeof carvings.points; if (frames[current].staging.used + bytes + 8 > frames[current].staging.size) submit(false);
        open(); flush_batch(); end_pass(); Buffer& s = frames[current].staging; s.used = (s.used + 7) & ~size_t(7); std::memcpy(s.at + s.used, carvings.points, bytes);
        VkBufferImageCopy c{}; c.bufferOffset = s.used; c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; c.imageExtent = {Carvings::Wide, Carvings::High, 1}; s.used += bytes;
        vkCmdCopyBufferToImage(frames[current].cmd, s.buffer, carved.image, VK_IMAGE_LAYOUT_GENERAL, 1, &c); everything(frames[current].cmd); return has_carved = true;
    }
    void stone_now(int y) {
        if (last_kind || last.x != 0 || last.w != 512) return;
        if (!has_carved && !take_carvings()) return;
        open(); flush_batch(); send_textures(); end_pass(); const Box a{0, y, 512, last.h}; const float part[4] = {view_side * size.sx, float(row(y)), 512 * size.sx, a.h * size.sy};
        VkCommandBuffer c = frames[current].cmd; begin(c, stones.view, StoneWide, StoneHigh, false); quad(to_screen, a, 0, {0, 0, float(StoneWide), float(StoneHigh), 0, 1}, 0, part); vkCmdEndRendering(c); everything(c); has_stone = true;
    }
    std::array<float, 4> whole(float more) const { const int up = last_wide && last_kind == 0 && last.x == 0 && last.w == 512 ? size.top : 0; return {(last.x + view_side - more) * size.sx, float(row(last.y) - up), (last.w + 2 * more) * size.sx, last.h * size.sy + 2 * up}; }
    // The finished picture as large as it fits, in its own shape, with black round it. A menu or movie is 4:3 inside a wide one.
    void shown(VkPipeline p, int w, int h, bool fill = false) {
        const bool wide = last_wide && last_kind == 0 && last.x == 0 && last.w == 512; const float more = wide ? view_side : 0;
        float fw = float(w), fh = float(h); if (!fill) fit(shape(wide || (set.stretched && last_kind == 0)), fw, fh);
        const VkViewport v{float(int((w - fw) / 2)), float(int((h - fh) / 2)), fw, fh, 0, 1};
        if (last_kind) { quad(p, last, last_kind, v); return; }
        if (wall_bright >= 0 && has_stone && last_on && !fill && !wide && (w - v.width >= 2 || h - v.height >= 2)) {      // the wall over the whole window, then the picture in its opening, in the shadow of the frame
            const float hole[4] = {v.x, v.y, v.width, v.height}; quad(p, last, 5, {0, 0, float(w), float(h), 0, 1}, 0, hole, 0, 0, wall_bright);
            quad(p, last, level() == 2 ? 4 : 0, v, 0, whole(0).data(), w - v.width >= 2 ? 1.f : 0.f, h - v.height >= 2 ? 1.f : 0.f, 1); return;
        }
        quad(p, last, level() == 2 ? 4 : 0, v, 0, whole(more).data());
    }
    void quad(VkPipeline p, const Box& a, int kind, const VkViewport& v, uint32_t tint = 0, const float* part = nullptr, float strip = 0, float shape = 0, float as = 0) {
        VkCommandBuffer c = frames[current].cmd; const VkRect2D r{{int(v.x), int(v.y)}, {uint32_t(v.width), uint32_t(v.height)}};
        vkCmdSetViewport(c, 0, 1, &v); vkCmdSetScissor(c, 0, 1, &r); vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, in_pass ? in_screen : p); vkCmdSetDepthTestEnable(c, VK_FALSE); vkCmdSetDepthWriteEnable(c, VK_FALSE);
        ScreenPush s{{float(a.x), float(a.y), float(a.w), float(a.h)}, kind, tint, strip, shape, as}; if (part) std::memcpy(s.area, part, sizeof s.area);
        vkCmdPushConstants(c, pipe_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof s, &s); vkCmdDraw(c, 3, 1, 0, 0);
    }
    void send_textures() {
        if (dirty.empty()) return;
        size_t bytes = 0; for (const Box& d : dirty) bytes += size_t(d.w) * d.h * 2 + 8;
        if (bytes > frames[current].staging.size) { dirty.assign(1, {0, 0, 1024, 512}); bytes = 0x100008; }
        if (frames[current].staging.used + bytes > frames[current].staging.size) submit(false);
        open(); end_pass(); Buffer& s = frames[current].staging; std::vector<VkBufferImageCopy> copies;
        for (const Box& d : dirty) {
            s.used = (s.used + 7) & ~size_t(7); VkBufferImageCopy c{}; c.bufferOffset = s.used; c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            c.imageOffset = {d.x, d.y, 0}; c.imageExtent = {uint32_t(d.w), uint32_t(d.h), 1};
            for (int y = 0; y < d.h; ++y) { std::memcpy(s.at + s.used, store_pixels + (d.y + y) * 1024 + d.x, d.w * 2); s.used += d.w * 2; }
            copies.push_back(c); if (dirty.size() > 1) { vkCmdCopyBufferToImage(frames[current].cmd, s.buffer, store.image, VK_IMAGE_LAYOUT_GENERAL, 1, &c); everything(frames[current].cmd); }
        }
        if (dirty.size() == 1) { vkCmdCopyBufferToImage(frames[current].cmd, s.buffer, store.image, VK_IMAGE_LAYOUT_GENERAL, 1, copies.data()); everything(frames[current].cmd); }
        dirty.clear();
    }

    void submit(bool finished) {
        if (!recording) return;
        end_pass(); Frame& f = frames[current]; uint32_t image = 0; const bool show = finished && set.window && acquire(f, image);
        if (show) {
            layout(f.cmd, swap_images[image], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
            begin(f.cmd, swap_views[image], swap_size.width, swap_size.height, true);
            if (last_on && last.w > 0) shown(to_window, int(swap_size.width), int(swap_size.height));
            vkCmdEndRendering(f.cmd); layout(f.cmd, swap_images[image], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        }
        if (clocks) { vkCmdWriteTimestamp2(f.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, clocks, uint32_t(current * 2 + 1)); f.timed = true; }
        check(vkEndCommandBuffer(f.cmd), "vkEndCommandBuffer"); recording = false; check(vkResetFences(device, 1, &f.done), "vkResetFences");
        VkCommandBufferSubmitInfo c{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO}; c.commandBuffer = f.cmd;
        VkSemaphoreSubmitInfo a{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}, r = a; a.semaphore = f.acquired; a.stageMask = r.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkSubmitInfo2 s{VK_STRUCTURE_TYPE_SUBMIT_INFO_2}; s.commandBufferInfoCount = 1; s.pCommandBufferInfos = &c;
        if (show) { r.semaphore = swap_ready[image]; s.waitSemaphoreInfoCount = s.signalSemaphoreInfoCount = 1; s.pWaitSemaphoreInfos = &a; s.pSignalSemaphoreInfos = &r; }
        check(vkQueueSubmit2(queue, 1, &s, f.done), "vkQueueSubmit2"); current ^= 1;
        if (show) {
            VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; p.waitSemaphoreCount = 1; p.pWaitSemaphores = &swap_ready[image]; p.swapchainCount = 1; p.pSwapchains = &swap; p.pImageIndices = &image;
            const VkResult v = vkQueuePresentKHR(queue, &p); if (v == VK_ERROR_OUT_OF_DATE_KHR || v == VK_SUBOPTIMAL_KHR) swap_stale = true; else check(v, "vkQueuePresentKHR");
            ++st.shown;
        }
    }

    bool acquire(Frame& f, uint32_t& image) {
        RECT r{}; GetClientRect(static_cast<HWND>(set.window), &r);
        if (uint32_t(r.right) != swap_size.width || uint32_t(r.bottom) != swap_size.height) swap_stale = true;
        for (int go = 0; go < 2; ++go) {
            if (swap_stale && !make_swapchain()) return false;   // minimised
            const VkResult v = vkAcquireNextImageKHR(device, swap, UINT64_MAX, f.acquired, VK_NULL_HANDLE, &image);
            if (v == VK_ERROR_OUT_OF_DATE_KHR) { swap_stale = true; continue; }
            check(v, "vkAcquireNextImageKHR"); return true;
        }
        return false;
    }
    void drop_swapchain() {
        for (VkImageView v : swap_views) vkDestroyImageView(device, v, nullptr);
        for (VkSemaphore s : swap_ready) vkDestroySemaphore(device, s, nullptr);
        swap_views.clear(); swap_ready.clear();
    }
    bool make_swapchain() {
        VkSurfaceCapabilitiesKHR caps; check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps), "surface size");
        if (!caps.currentExtent.width || !caps.currentExtent.height) return false;
        vkQueueWaitIdle(queue); drop_swapchain(); const VkSwapchainKHR old = swap;
        uint32_t n = 0; vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &n, nullptr); std::vector<VkPresentModeKHR> modes(n); vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &n, modes.data());
        // A screen that follows our pictures wants them at once; it is only held back by V-Sync proper. The mode for waiting is the one every card has.
        const auto has = [&](VkPresentModeKHR m) { return std::count(modes.begin(), modes.end(), m) != 0; }; VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
        if (set.sync == NoWait || (set.sync == Adaptive && set.variable)) { if (has(VK_PRESENT_MODE_IMMEDIATE_KHR)) mode = VK_PRESENT_MODE_IMMEDIATE_KHR; else if (has(VK_PRESENT_MODE_MAILBOX_KHR)) mode = VK_PRESENT_MODE_MAILBOX_KHR; }
        else if (set.sync == Adaptive && has(VK_PRESENT_MODE_FIFO_RELAXED_KHR)) mode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        static const char* const modes_are[] = {"at once", "newest picture", "waits for the screen", "waits unless late"}; std::fprintf(stderr, "[vulkan] window %u x %u, pictures shown: %s\n", caps.currentExtent.width, caps.currentExtent.height, modes_are[std::min(int(mode), 3)]);
        VkSwapchainCreateInfoKHR c{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR}; c.surface = surface; c.minImageCount = std::max(caps.minImageCount + 1, 3u);
        if (caps.maxImageCount) c.minImageCount = std::min(c.minImageCount, caps.maxImageCount);
        c.imageFormat = swap_format; c.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR; c.imageExtent = caps.currentExtent; c.imageArrayLayers = 1;
        c.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; c.preTransform = caps.currentTransform; c.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        c.presentMode = mode; c.clipped = VK_TRUE; c.oldSwapchain = old;
        check(vkCreateSwapchainKHR(device, &c, nullptr, &swap), "vkCreateSwapchainKHR"); if (old) vkDestroySwapchainKHR(device, old, nullptr);
        swap_size = caps.currentExtent; vkGetSwapchainImagesKHR(device, swap, &n, nullptr); swap_images.resize(n); vkGetSwapchainImagesKHR(device, swap, &n, swap_images.data());
        for (VkImage i : swap_images) { swap_views.push_back(view_of(i, swap_format)); swap_ready.push_back(semaphore()); }
        swap_stale = false; return true;
    }
    VkSemaphore semaphore() { VkSemaphoreCreateInfo c{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VkSemaphore s{}; check(vkCreateSemaphore(device, &c, nullptr, &s), "vkCreateSemaphore"); return s; }

    // Start and stop
    void start() try {
        dll = LoadLibraryA("vulkan-1.dll"); if (!dll) throw std::runtime_error("Vulkan is not installed (vulkan-1.dll)");
        get_instance_proc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<void*>(GetProcAddress(dll, "vkGetInstanceProcAddr")));
#define LOAD_G(n) n = reinterpret_cast<PFN_##n>(get_instance_proc(nullptr, #n));
#define LOAD_I(n) n = reinterpret_cast<PFN_##n>(get_instance_proc(instance, #n));
#define LOAD_D(n) n = reinterpret_cast<PFN_##n>(vkGetDeviceProcAddr(device, #n)); if (!n) throw std::runtime_error("the graphics driver lacks " #n);
        GLOBAL_FNS(LOAD_G)
        uint32_t version = VK_API_VERSION_1_0; if (vkEnumerateInstanceVersion) vkEnumerateInstanceVersion(&version);
        if (version < VK_API_VERSION_1_3) throw std::runtime_error("the graphics driver is too old for Vulkan 1.3");
        std::vector<const char*> layers, extensions; const char* validation = "VK_LAYER_KHRONOS_validation";
        if (set.validate) {
            uint32_t n = 0; vkEnumerateInstanceLayerProperties(&n, nullptr); std::vector<VkLayerProperties> l(n); vkEnumerateInstanceLayerProperties(&n, l.data());
            if (std::none_of(l.begin(), l.end(), [&](auto& p) { return !std::strcmp(p.layerName, validation); })) throw std::runtime_error("the Vulkan validation layer is not installed");
            layers.push_back(validation); extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }
        if (set.window) { extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME); extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME); }
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO}; app.pApplicationName = "Atlantis"; app.apiVersion = VK_API_VERSION_1_3;
        VkDebugUtilsMessengerCreateInfoEXT dbg{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT}; dbg.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        dbg.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT; dbg.pfnUserCallback = message; dbg.pUserData = this;
        const VkValidationFeatureEnableEXT sync[] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
        VkValidationFeaturesEXT vf{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT}; vf.enabledValidationFeatureCount = 1; vf.pEnabledValidationFeatures = sync;
        VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ic.pApplicationInfo = &app; ic.enabledLayerCount = uint32_t(layers.size()); ic.ppEnabledLayerNames = layers.data();
        ic.enabledExtensionCount = uint32_t(extensions.size()); ic.ppEnabledExtensionNames = extensions.data(); if (set.validate) ic.pNext = &vf;
        check(vkCreateInstance(&ic, nullptr, &instance), "vkCreateInstance"); INSTANCE_FNS(LOAD_I)
        if (set.validate) check(reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(get_instance_proc(instance, "vkCreateDebugUtilsMessengerEXT"))(instance, &dbg, nullptr, &messenger), "debug messages");
        if (set.window) {
            VkWin32SurfaceCreateInfoKHR s{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR}; s.hinstance = GetModuleHandle(nullptr); s.hwnd = static_cast<HWND>(set.window);
            check(vkCreateWin32SurfaceKHR(instance, &s, nullptr, &surface), "vkCreateWin32SurfaceKHR");
        }
        pick_card(); make_device(); make_objects();
    } catch (...) { stop(); throw; }

    void pick_card() {
        uint32_t n = 0; vkEnumeratePhysicalDevices(instance, &n, nullptr); std::vector<VkPhysicalDevice> all(n); vkEnumeratePhysicalDevices(instance, &n, all.data()); int best = -1;
        for (VkPhysicalDevice d : all) {
            VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(d, &p); if (p.apiVersion < VK_API_VERSION_1_3) continue;
            uint32_t q = 0; vkGetPhysicalDeviceQueueFamilyProperties(d, &q, nullptr); std::vector<VkQueueFamilyProperties> fam(q); vkGetPhysicalDeviceQueueFamilyProperties(d, &q, fam.data());
            for (uint32_t i = 0; i < q; ++i) {
                VkBool32 can = VK_TRUE; if (surface) vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surface, &can);
                const int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
                if (can && fam[i].queueFlags & VK_QUEUE_GRAPHICS_BIT && score > best) { best = score; gpu = d; props = p; family = i; }
            }
        }
        if (best < 0) throw std::runtime_error("no graphics card with Vulkan 1.3");
        vkGetPhysicalDeviceMemoryProperties(gpu, &memory);
        if (set.scale) set.scale = std::max(1, std::min<int>(set.scale, props.limits.maxImageDimension2D / 1366));   // 1366: the widest picture, 32:9
        if (!surface) return;
        n = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, nullptr); std::vector<VkSurfaceFormatKHR> f(n); vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, f.data());
        auto has = [&](VkFormat w) { return std::any_of(f.begin(), f.end(), [&](auto& x) { return x.format == w; }); };
        swap_format = has(VK_FORMAT_B8G8R8A8_UNORM) ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM; if (!has(swap_format)) throw std::runtime_error("no usable window format");
    }

    void make_device() {
        VkPhysicalDeviceVulkan13Features have{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES}; VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &have, {}};
        vkGetPhysicalDeviceFeatures2(gpu, &f2); if (!have.dynamicRendering || !have.synchronization2) throw std::runtime_error("the graphics card lacks a needed Vulkan 1.3 feature");
        VkPhysicalDeviceVulkan13Features want{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES}; want.dynamicRendering = want.synchronization2 = want.shaderDemoteToHelperInvocation = VK_TRUE;
        const float one = 1; VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; q.queueFamilyIndex = family; q.queueCount = 1; q.pQueuePriorities = &one;
        const char* ext = VK_KHR_SWAPCHAIN_EXTENSION_NAME; VkDeviceCreateInfo c{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; c.pNext = &want; c.queueCreateInfoCount = 1; c.pQueueCreateInfos = &q;
        if (surface) { c.enabledExtensionCount = 1; c.ppEnabledExtensionNames = &ext; }
        check(vkCreateDevice(gpu, &c, nullptr, &device), "vkCreateDevice"); DEVICE_FNS(LOAD_D) if (surface) { SWAP_FNS(LOAD_D) }
        vkGetDeviceQueue(device, family, 0, &queue);
    }

    Image make_screen(int w, int h) {
        return make_image(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    }
    Image make_depth(const Size& s) {                   // into the commands being written now
        Image i = make_image(s.w, s.half * 2, Deep, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT); open(); layout(frames[current].cmd, i.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_ASPECT_DEPTH_BIT); return i;
    }
    void bind_images() {
        const VkDescriptorImageInfo info[5] = {{nearest, store.view, VK_IMAGE_LAYOUT_GENERAL}, {sampler, screen.view, VK_IMAGE_LAYOUT_GENERAL}, {sampler, aside.view, VK_IMAGE_LAYOUT_GENERAL}, {sampler, stones.view, VK_IMAGE_LAYOUT_GENERAL}, {nearest, carved.view, VK_IMAGE_LAYOUT_GENERAL}};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstSet = descriptors; w.descriptorCount = 5; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = info;
        vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
    }

    void make_objects() {
        VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; pc.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; pc.queueFamilyIndex = family;
        check(vkCreateCommandPool(device, &pc, nullptr, &pool), "vkCreateCommandPool");
        for (Frame& f : frames) {
            VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1}; check(vkAllocateCommandBuffers(device, &a, &f.cmd), "vkAllocateCommandBuffers");
            VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT}; check(vkCreateFence(device, &fc, nullptr, &f.done), "vkCreateFence"); f.acquired = semaphore();
            f.vertices = make_buffer(sizeof(Vertex) * 6 * 40000, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT); f.staging = make_buffer(4 << 20, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        }
        store = make_image(1024, 512, VK_FORMAT_R16_UINT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        size = wanted(); screen = make_screen(size.w, size.half * 2); aside = make_screen(size.w, size.half); stones = make_screen(StoneWide, StoneHigh);
        carved = make_image(Carvings::Wide, Carvings::High, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        VkQueryPoolCreateInfo qp{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; qp.queryType = VK_QUERY_TYPE_TIMESTAMP; qp.queryCount = 4; if (props.limits.timestampComputeAndGraphics) check(vkCreateQueryPool(device, &qp, nullptr, &clocks), "vkCreateQueryPool");
        VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sc.magFilter = sc.minFilter = VK_FILTER_LINEAR;
        sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; check(vkCreateSampler(device, &sc, nullptr, &sampler), "vkCreateSampler");
        sc.magFilter = sc.minFilter = VK_FILTER_NEAREST; check(vkCreateSampler(device, &sc, nullptr, &nearest), "vkCreateSampler");
        VkDescriptorSetLayoutBinding b[5]{}; b[1].binding = 1; b[2].binding = 2; b[3].binding = 3; b[4].binding = 4; for (auto& x : b) { x.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; x.descriptorCount = 1; x.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; }
        VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 5, b}; check(vkCreateDescriptorSetLayout(device, &lc, nullptr, &set_layout), "descriptor layout");
        const VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 5}; VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 1, 1, &ps};
        check(vkCreateDescriptorPool(device, &dp, nullptr, &set_pool), "descriptor pool"); VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, set_pool, 1, &set_layout};
        check(vkAllocateDescriptorSets(device, &da, &descriptors), "descriptors"); bind_images();
        const VkPushConstantRange pr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ScreenPush)};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &set_layout, 1, &pr}; check(vkCreatePipelineLayout(device, &pl, nullptr, &pipe_layout), "pipeline layout");
        scene = pipeline(scene_vert, sizeof scene_vert, scene_frag, sizeof scene_frag, true, 1, VK_FORMAT_R8G8B8A8_UNORM, true);
        scene_subtract = pipeline(scene_vert, sizeof scene_vert, scene_frag, sizeof scene_frag, true, 2, VK_FORMAT_R8G8B8A8_UNORM, true);
        to_screen = pipeline(screen_vert, sizeof screen_vert, screen_frag, sizeof screen_frag, false, 0, VK_FORMAT_R8G8B8A8_UNORM);
        in_screen = pipeline(screen_vert, sizeof screen_vert, screen_frag, sizeof screen_frag, false, 0, VK_FORMAT_R8G8B8A8_UNORM, true);
        if (surface) to_window = pipeline(screen_vert, sizeof screen_vert, screen_frag, sizeof screen_frag, false, 0, swap_format);
        // All pictures start black
        depth = make_depth(size); open(); VkCommandBuffer c = frames[current].cmd; layout(c, store.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); layout(c, screen.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        layout(c, aside.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); layout(c, stones.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); layout(c, carved.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
        begin(c, screen.view, screen.w, screen.h, true); vkCmdEndRendering(c); begin(c, aside.view, aside.w, aside.h, true); vkCmdEndRendering(c); everything(c);
    }

    VkShaderModule module(const uint32_t* code, size_t bytes) {
        VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, bytes, code}; VkShaderModule m{}; check(vkCreateShaderModule(device, &c, nullptr, &m), "vkCreateShaderModule"); return m;
    }
    VkPipeline pipeline(const uint32_t* vs, size_t vn, const uint32_t* fs, size_t fn, bool vertices, int blend, VkFormat format, bool deep = false) {   // blend 0 none, 1 add, 2 subtract
        VkPipelineShaderStageCreateInfo stage[2]{}; for (auto& s : stage) { s.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; s.pName = "main"; }
        stage[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stage[0].module = module(vs, vn); stage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stage[1].module = module(fs, fn);
        const VkVertexInputBindingDescription bind{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription at[10] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R8G8B8A8_UNORM, 12}, {2, 0, VK_FORMAT_R16G16_UINT, 16}, {3, 0, VK_FORMAT_R32_UINT, 20}, {4, 0, VK_FORMAT_R32_UINT, 24}, {5, 0, VK_FORMAT_R8G8B8A8_UNORM, 28}, {6, 0, VK_FORMAT_R32_SFLOAT, 32}, {7, 0, VK_FORMAT_R32_UINT, 36}, {8, 0, VK_FORMAT_R32_SFLOAT, 40}, {9, 0, VK_FORMAT_R32_UINT, 44}};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; if (vertices) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bind; vi.vertexAttributeDescriptionCount = 10; vi.pVertexAttributeDescriptions = at; }
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT; ba.blendEnable = blend != 0;
        ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; ba.colorBlendOp = ba.alphaBlendOp = blend == 2 ? VK_BLEND_OP_REVERSE_SUBTRACT : VK_BLEND_OP_ADD;
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = 1; cb.pAttachments = &ba;
        const VkDynamicState dyn[4] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE}; VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 4, dyn}; VkPipelineDepthStencilStateCreateInfo dt{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; dt.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
        VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &format; ri.depthAttachmentFormat = deep ? Deep : VK_FORMAT_UNDEFINED;
        VkGraphicsPipelineCreateInfo c{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; c.stageCount = 2; c.pStages = stage; c.pVertexInputState = &vi; c.pInputAssemblyState = &ia; c.pViewportState = &vp; c.pRasterizationState = &rs;
        c.pMultisampleState = &ms; c.pDepthStencilState = &dt; c.pColorBlendState = &cb; c.pDynamicState = &ds; c.layout = pipe_layout; VkPipeline p{}; const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &c, nullptr, &p);
        for (auto& s : stage) vkDestroyShaderModule(device, s.module, nullptr);
        check(r, "vkCreateGraphicsPipelines"); return p;
    }

    void stop() {
        if (device && vkDeviceWaitIdle && vkCmdDraw) {
            vkDeviceWaitIdle(device); drop_swapchain(); if (swap) vkDestroySwapchainKHR(device, swap, nullptr);
            for (VkPipeline p : {scene, scene_subtract, in_screen, to_screen, to_window}) vkDestroyPipeline(device, p, nullptr);
            vkDestroyQueryPool(device, clocks, nullptr); vkDestroyPipelineLayout(device, pipe_layout, nullptr); vkDestroyDescriptorPool(device, set_pool, nullptr); vkDestroyDescriptorSetLayout(device, set_layout, nullptr); vkDestroySampler(device, sampler, nullptr); vkDestroySampler(device, nearest, nullptr);
            drop(store); drop(screen); drop(aside); drop(stones); drop(carved); drop(depth); for (Frame& f : frames) { drop(f.vertices); drop(f.staging); vkDestroyFence(device, f.done, nullptr); vkDestroySemaphore(device, f.acquired, nullptr); }
            vkDestroyCommandPool(device, pool, nullptr); vkDestroyDevice(device, nullptr);
        }
        if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (messenger) reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(get_instance_proc(instance, "vkDestroyDebugUtilsMessengerEXT"))(instance, messenger, nullptr);
        // With the checks on (tests only) the instance is left to Windows: unloading the checking layer can wait for itself for ever.
        if (instance && vkDestroyInstance && !messenger) vkDestroyInstance(instance, nullptr);
        // vulkan-1.dll stays loaded: drivers and layers have threads of their own, which unloading can catch half way
        device = {}; surface = {}; messenger = {}; instance = {}; dll = {};
    }
};
}

std::unique_ptr<Vulkan> Vulkan::create(const Settings& s, std::string& why_not) {
    try { return std::make_unique<Impl>(s); } catch (const std::exception& e) { why_not = e.what(); return nullptr; }
}
}
