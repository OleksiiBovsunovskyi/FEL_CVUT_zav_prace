module;

#include <array>
#include <filesystem>
#include <functional>

module DeferredRenderer;

import vulkan;
import Metrics;
import Frame;
import GPUTypes;
import Logger;
import MeshDrawResources;
import TextureManager;
import VisibilityBufferImageDesc;
import RendererConfig;

bool DeferredRenderer::init(VulkanContext& ctx, ShaderLoader& shaderLoader,
                            const std::filesystem::path& meshShaderPath,
                            const std::filesystem::path& fragmentShaderPath,
                            const std::filesystem::path& visibilityMeshShaderPath,
                            const std::filesystem::path& visibilityFragmentShaderPath,
                            vk::Format colorFormat, vk::Extent2D extent,
                            vk::DescriptorSetLayout textureLayout) {
    if (!visibilityPass_.init(ctx.device(), shaderLoader, visibilityMeshShaderPath,
                              visibilityFragmentShaderPath, visibilityBufferDesc(extent).format,
                              DEPTH_FORMAT, ctx.cmdDrawMeshTasksIndirectCount(), textureLayout)) {
        logError("DeferredRenderer::init: failed to initialize visibility pass");
        destroy();
        return false;
    }
    if (!drawPass_.init(ctx.device(), shaderLoader, meshShaderPath, fragmentShaderPath,
                        colorFormat, DEPTH_FORMAT, ctx.cmdDrawMeshTasksIndirectCount(),
                        textureLayout, true, true)) {
        logError("DeferredRenderer::init: failed to initialize draw pass");
        destroy();
        return false;
    }
    return true;
}

void DeferredRenderer::destroy() {
    drawPass_.destroy();
    visibilityPass_.destroy();
}

void DeferredRenderer::render(const RenderInputs& inputs, SharedResources& sharedResources) {
    Frame::Recording& recording = inputs.recording;
    const PreparedMeshDraw& preparedMeshDraw = inputs.preparedMeshDraw;
    const vk::CommandBuffer cmd = recording.commandBuffer();

    vk::RenderingAttachmentInfo depthAttachment = sharedResources.getDepthAttachment(recording);
    TextureSlot visibilityBufferSlot{};

    if (preparedMeshDraw) {
        vk::RenderingAttachmentInfo visibilityAttachment =
            sharedResources.getVisibilityAttachment(recording);
        vk::RenderingInfo visibilityRenderingInfo{};
        visibilityRenderingInfo.renderArea = vk::Rect2D{{0, 0}, recording.extent()};
        visibilityRenderingInfo.layerCount = 1;
        visibilityRenderingInfo.colorAttachmentCount = 1;
        visibilityRenderingInfo.pColorAttachments = &visibilityAttachment;
        visibilityRenderingInfo.pDepthAttachment = &depthAttachment;

        cmd.beginRendering(visibilityRenderingInfo);
        GPUVisibilityPassPush visibilityPush{
            .frame = inputs.frameData,
            .drawData = preparedMeshDraw.drawData,
            .instances = preparedMeshDraw.instances,
            .depthPyramidSlot = inputs.depthPyramidSlot.value,
        };
        visibilityPass_.record(cmd, recording.extent(), visibilityPush,
                               preparedMeshDraw.indirectCommands,
                               preparedMeshDraw.indirectCount,
                               preparedMeshDraw.instanceCount, inputs.textureSet);
        inputs.timings.mark(cmd, &FrameMetrics::visibilityPass);
        cmd.endRendering();

        depthAttachment.loadOp = vk::AttachmentLoadOp::eLoad;
        visibilityBufferSlot = sharedResources.getSampledVisibilitySlot(recording);
    }

    const vk::RenderingAttachmentInfo colorAttachment =
        recording.getColorAttachment(vk::ClearColorValue{COLOR_CLEAR});
    vk::RenderingInfo drawRenderingInfo{};
    drawRenderingInfo.renderArea = vk::Rect2D{{0, 0}, recording.extent()};
    drawRenderingInfo.layerCount = 1;
    drawRenderingInfo.colorAttachmentCount = 1;
    drawRenderingInfo.pColorAttachments = &colorAttachment;
    drawRenderingInfo.pDepthAttachment = &depthAttachment;

    cmd.beginRendering(drawRenderingInfo);
    if (preparedMeshDraw) {
        GPUDeferredDrawPush deferredDrawPush{
            .frame = inputs.frameData,
            .drawData = preparedMeshDraw.drawData,
            .instances = preparedMeshDraw.instances,
            .materials = inputs.materials,
            .depthPyramidSlot = inputs.depthPyramidSlot.value,
            .visibilityBufferSlot = visibilityBufferSlot.value
        };
        drawPass_.record(cmd, recording.extent(), deferredDrawPush, inputs.textureSet);
        inputs.timings.mark(cmd, &FrameMetrics::drawPass);
    }
    if (inputs.drawCallback) {
        inputs.drawCallback(cmd, recording.extent());
        inputs.timings.mark(cmd, &FrameMetrics::drawCallback);
    }
    cmd.endRendering();
}
