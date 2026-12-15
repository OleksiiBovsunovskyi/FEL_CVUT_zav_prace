module;

#include <filesystem>

export module DeferredRenderer;

import vulkan;
import VulkanContext;
import DrawPass;
import RenderInputs;
import ShadersLoader;
import GPUVisibilityPass;
import GPUDeferredDrawPush;
import SharedResources;

/**
 * Records the visibility pass followed by the deferred draw pass.
 */
export class DeferredRenderer
{
public:
    DeferredRenderer() = default;
    ~DeferredRenderer() { destroy(); }

    DeferredRenderer(const DeferredRenderer&)            = delete;
    DeferredRenderer& operator=(const DeferredRenderer&) = delete;

    /**
     * Creates the mesh-draw pipeline.
     * @param ctx Vulkan context supplying device and indirect-draw function.
     * @param shaderLoader loads the task, mesh and fragment shader modules.
     * @param drawShaders shader sources of the deferred draw pass;
     * @param visibilityShaders shader sources of the visibility pass.
     * @param colorFormat swapchain format.
     * @param extent rendering size in texels.
     * @param textureLayout TextureManager's bindless set layout, bound as set 0.
     * @return false on pipeline creation failure.
     */
    [[nodiscard]] bool init(VulkanContext& ctx, ShaderLoader& shaderLoader,
                            const DrawPassShaders& drawShaders,
                            const DrawPassShaders& visibilityShaders,
                            vk::Format colorFormat, vk::Extent2D extent,
                            vk::DescriptorSetLayout textureLayout);

    /// Destroys both pipelines. Safe to call twice.
    void destroy();

    /**
     * Records the visibility pass and the deferred draw pass of the prepared mesh draw, then the draw callback.
     * @param inputs per-recording inputs.
     * @param sharedResources owner of the depth and visibility attachments used by this recording.
     */
    void render(const RenderInputs& inputs, SharedResources& sharedResources);

private:
    DrawPass<GPUDeferredDrawPush> drawPass_;
    DrawPass<GPUVisibilityPassPush> visibilityPass_;
};
