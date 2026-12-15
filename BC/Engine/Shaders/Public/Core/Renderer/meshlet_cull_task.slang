import GPUTypes;
import GPURendererConstants;
import SphereVisibilityTest;
import common_mesh;
import meshlet_geometry;

[[vk::push_constant]] ConstantBuffer<GPUMeshDrawPushHeader> pc;
[[vk::binding(0, 0)]] Sampler2D textures[];

groupshared MeshletTaskPayload payload;
groupshared uint visibleCount;
groupshared uint visibleTriangles;

[shader("amplification")]
[numthreads(TASK_GROUP_SIZE, 1, 1)]
void main(uint groupId : SV_GroupID,
          uint laneId  : SV_GroupIndex,
          uint drawId  : SV_DrawIndex)
{
    if (laneId == 0) {
        visibleCount     = 0;
        visibleTriangles = 0;
        payload.drawId   = drawId;
    }
    GroupMemoryBarrierWithGroupSync();

    const GPUDrawData draw = pc.drawData[drawId];
    const Mesh mesh = draw.mesh[0];
    const uint firstMeshlet = groupId * TASK_GROUP_SIZE;
    const uint meshletIndex = firstMeshlet + laneId;

    if (meshletIndex < mesh.meshletCount) {
        const Meshlet meshlet = mesh.meshlets[meshletIndex];
        const float4x4 modelToWorld = pc.instances[draw.instanceIndex].unpackTransform();
        const float4 meshletSphere = worldSphere(modelToWorld, meshlet.unpackBoundingSphere(mesh.grid));
        if (isMeshletVisible(pc.frame, textures[pc.depthPyramidSlot], meshletSphere)) {
            uint slot;
            InterlockedAdd(visibleCount, 1, slot);
            InterlockedAdd(visibleTriangles, meshlet.triangleCount);
            payload.meshletIndices[slot] = meshletIndex;
        }
    }
    GroupMemoryBarrierWithGroupSync();

    if (laneId == 0) {
        const uint tested = min(TASK_GROUP_SIZE, mesh.meshletCount - firstMeshlet);
        addMetricCounters(pc.frame, visibleCount, tested - visibleCount, visibleTriangles);
    }
    DispatchMesh(visibleCount, 1, 1, payload);
}
