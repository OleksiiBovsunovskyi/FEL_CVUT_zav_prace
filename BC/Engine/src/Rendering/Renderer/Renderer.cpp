module;

#include <algorithm>
#include <filesystem>
#include <span>
#include <utility>

#include <glm/glm.hpp>

module Renderer;

import vulkan;
import Metrics;
import Logger;
import VkUtil;
import Image;
import ComputePass;
import Resource;
import RendererConfig;
import DrawPass;

constexpr const char* MESHLET_CULL_TASK_SHADER = "Core/Renderer/meshlet_cull_task.slang";

bool Renderer::init(VulkanContext& ctx, ShaderLoader& shaderLoader,
                    vk::Format colorFormat, vk::Extent2D extent,
                    TextureManager& textures) {
    textures_ = &textures;
    if (!meshDrawResources_.init(ctx, shaderLoader,
                                 "Core/scatter_instances.slang",
                                 "Core/build_draw_commands.slang", textures.layout())) {
        destroy();
        return false;
    }

    if (!frameRecord_.init(ctx, "frame")) {
        destroy();
        return false;
    }

    if (!sharedResources_.init(ctx, extent, textures)) {
        destroy();
        return false;
    }
    //TODO: Add mesh shader override.
    if (!forward_.init(ctx, shaderLoader,
                       DrawPassShaders{
                           .mesh         = "Core/Renderer/Forward/forward_mesh.slang",
                           .fragment     = "Core/Renderer/Forward/forward_frag.slang",
                           .task         = MESHLET_CULL_TASK_SHADER,
                           .meshFromTask = "Core/Renderer/Forward/forward_mesh_from_task.slang",
                       },
                       colorFormat, extent, textures.layout())) {
        destroy();
        return false;
    }
    if (!deferred_.init(ctx, shaderLoader,
        DrawPassShaders{
            .mesh     = "Core/Renderer/Deferred/deferred_mesh.slang",
            .fragment = "Core/Renderer/Deferred/DirectlySampleVBuffer/deferred_vBuffer_direct_frag.slang",
        },
        DrawPassShaders{
            .mesh         = "Core/Renderer/Deferred/visibility_buffer_mesh.slang",
            .fragment     = "Core/Renderer/Deferred/visibility_buffer_frag.slang",
            .task         = MESHLET_CULL_TASK_SHADER,
            .meshFromTask = "Core/Renderer/Deferred/visibility_buffer_mesh_from_task.slang",
        },
        colorFormat,
        extent,
        textures.layout())) {
        destroy();
        return false;
    }
    if (!drawStats_.init(ctx)) {
        destroy();
        return false;
    }

    if (!timings_.init(ctx)) logError("Renderer: GPU pass timings unavailable");
    

    depthPyramidCounterUnset_ = true;
    depthPyramidPush_.pyramidMip0Slot = sharedResources_.getDepthPyramid().storageMips().first.value;
    depthPyramidPush_.mipCount        = sharedResources_.getDepthPyramid().storageMips().count;
    //Prepare depth pyramid build pass
    if (!depthPyramidPass_.init(ctx.device(), shaderLoader, "Core/build_depth_pyramid.slang",
                                textures.layout()))
    {
        logError("Renderer: depth pyramid build pass initialization failed");
        destroy();
        return false;
    }
    if (!depthPyramidCounter_.init(ctx, sizeof(GPUDepthPyramidCounter), GPU_DATA_USAGE,
                                   "depth pyramid counter")) {
        destroy();
        return false;
    }
    depthPyramidPush_.counter =
        depthPyramidCounter_.span<GPUDepthPyramidCounter>(1).gpu.data;
    return true;
}

void Renderer::destroy() {
    depthPyramidCounter_.destroy();
    depthPyramidPass_.destroy();
    timings_.destroy();
    drawStats_.destroy();
    deferred_.destroy();
    forward_.destroy();
    sharedResources_.destroy();
    frameRecord_.destroy();
    meshDrawResources_.destroy();
}

void Renderer::setDrawCallback(DrawFn cb) {
    draw_ = std::move(cb);
}

void Renderer::render(Frame::Recording& recording,
                      std::span<const Instance> instances,
                      std::span<const uint32_t> changed,
                      const glm::mat4& viewProjection,
                      const glm::vec3& cameraPosition,
                      GpuPtr<GPUMaterial> materials,
                      CpuTimings& cpuTimings) {
    timings_.beginFrame(recording);

    if (depthPyramidCounterUnset_) {
        depthPyramidCounter_.use(recording.commandBuffer(), TRANSFER_WRITE);
        fillBufferWithZero(recording.commandBuffer(), depthPyramidCounter_.region());
        depthPyramidCounterUnset_ = false;
    }
    RegisteredImage& depthPyramid = sharedResources_.getDepthPyramid();

    //Prepare frame data. 
    const GpuPtr<GPUFrameData> frame = frameRecord_.write(
        recording.commandBuffer(), recording.frameInFlight(),
        GPUFrameData{
            .camera       = GPUCameraData{viewProjection, glm::vec4(cameraPosition, 1.0f)},
            .drawCounters = drawStats_.beginFrame(recording, static_cast<uint32_t>(instances.size())),
            .debugShowMeshlets = debugFlags_.showMeshlets,
            .debugShowMeshletSpheres = debugFlags_.showMeshletSpheres,
            .debugDrawNormals = debugFlags_.drawNormals,
            .useHiZOC = settings_.bUseHiZOC && depthPyramidBuiltLastFrame_,
            .debugShowVertexPositionSize = debugFlags_.showVertexPositionSize,
            .hiZViewProj = depthPyramidViewProjection_,
            .useTaskShaderCulling = settings_.bUseTaskShaderCulling,
        },
        FRAME_DATA_READ);
    cpuTimings.mark(&CpuMetrics::writeFrameData);

    //Push changed instances to gpu
    const PreparedMeshDraw meshDraw =
        meshDrawResources_.prepare(recording, instances, changed, frame, textures_->set(),
                                   depthPyramid.sampledSlot(), timings_);
    cpuTimings.mark(&CpuMetrics::prepareMeshDraw);

    //Mesh shader samples depth pyramid, we need to transition it for the draw passes
    depthPyramid.image().use(recording.commandBuffer(), DEPTH_PYRAMID_SAMPLED_READ);
    const RenderInputs renderInputs{
        .recording        = recording,
        .preparedMeshDraw = meshDraw,
        .frameData        = frame,
        .materials        = materials,
        .textureSet       = textures_->set(),
        .drawCallback     = draw_,
        .timings          = timings_,
        .depthPyramidSlot = depthPyramid.sampledSlot(),
        .useTaskShaderCulling = settings_.bUseTaskShaderCulling,
    };
    if (settings_.bUseDeferred) {
        deferred_.render(renderInputs, sharedResources_);
    } else {
        forward_.render(renderInputs, sharedResources_.getDepthAttachment(recording));
    }
    //Depth updated, we can update depth pyramid
    if (settings_.bUseHiZOC)
    {
        const vk::CommandBuffer cmd = recording.commandBuffer();
        //Set sampled depth image slot
        depthPyramidPush_.depthSlot = sharedResources_.getSampledDepthSlot(recording).value;

        // Counter and depth pyramid are read and written by the build compute pass.
        use(cmd, {{depthPyramidCounter_, COMPUTE_WRITE},
                  {depthPyramid.image(), DEPTH_PYRAMID_COMPUTE_READ_WRITE}});

        const vk::Extent3D pyramidExtent = depthPyramid.image().desc().extent;
        depthPyramidPass_.recordGroups(cmd, depthPyramidPush_,
                                       std::max(1u, pyramidExtent.width / DEPTH_PYRAMID_TILE),
                                       std::max(1u, pyramidExtent.height / DEPTH_PYRAMID_TILE),
                                       textures_->set());

        timings_.mark(cmd, &FrameMetrics::buildDepthPyramid);
        depthPyramidViewProjection_ = viewProjection;
    }
    depthPyramidBuiltLastFrame_ = settings_.bUseHiZOC;
    
    //Write stat for the frame end
    drawStats_.endFrame(recording);
    cpuTimings.mark(&CpuMetrics::recordPasses);
}

bool Renderer::resize(vk::Extent2D extent) {
    if (!sharedResources_.resize(extent)) return false;
    depthPyramidCounterUnset_   = true;
    depthPyramidBuiltLastFrame_ = false;
    depthPyramidPush_.pyramidMip0Slot = sharedResources_.getDepthPyramid().storageMips().first.value;
    depthPyramidPush_.mipCount        = sharedResources_.getDepthPyramid().storageMips().count;
    return true;
}
