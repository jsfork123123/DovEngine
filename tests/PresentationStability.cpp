#include <DovEngine/RHI.hpp>
#include <SDL3/SDL.h>
#include <volk.h>
#include <iostream>

using namespace Dov;
static PFN_vkAcquireNextImageKHR acquire;
static PFN_vkQueuePresentKHR present;
static bool stale;

// Keep the actual acquire, render, semaphore waits and present. Only inject
// WSI status codes that a headless driver rarely reports on its own.
static VKAPI_ATTR VkResult VKAPI_CALL acquireStatus(VkDevice device, VkSwapchainKHR chain, uint64_t timeout,
                                                    VkSemaphore semaphore, VkFence fence, uint32_t *index) {
    if (stale) {
        stale = false;
        return VK_ERROR_OUT_OF_DATE_KHR;
    }
    auto r = acquire(device, chain, timeout, semaphore, fence, index);
    return r == VK_SUCCESS ? VK_SUBOPTIMAL_KHR : r;
}
static VKAPI_ATTR VkResult VKAPI_CALL presentStatus(VkQueue queue, const VkPresentInfoKHR *info) {
    auto r = present(queue, info);
    return r == VK_SUCCESS ? VK_SUBOPTIMAL_KHR : r;
}
int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    auto window = SDL_CreateWindow("Stability", 320, 240, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
    if (!window)
        return 2;
    auto r = renderer("Vulkan", {window});
    acquire = vkAcquireNextImageKHR;
    present = vkQueuePresentKHR;
    vkAcquireNextImageKHR = acquireStatus;
    vkQueuePresentKHR = presentStatus;
    Scene scene;
    scene.create("Object", "Cube");
    auto f = compose(scene, Camera{}, glm::translate(Mat4(1), Vec3(0, 0, 3)), 4.f / 3, false, true);
    for (int i = 0; i < 12; i++)
        r->present(f, 320, 240);
    auto steady = r->counters();
    stale = true;
    r->present(f, 320, 240);
    r->present(f, 320, 240);
    SDL_SetWindowSize(window, 480, 360);
    SDL_SyncWindow(window);
    for (int i = 0; i < 4; i++)
        r->present(f, 480, 360);
    auto end = r->counters();
    vkAcquireNextImageKHR = acquire;
    vkQueuePresentKHR = present;
    r.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::cout << "Steady swapchain creations: " << steady.rebuilds << ", total: " << end.rebuilds
              << ", frames: " << end.frames << ", readbacks: " << end.readbacks << std::endl;
    return steady.rebuilds != 1 || end.rebuilds != 3 || end.frames != 17 || end.readbacks;
}
