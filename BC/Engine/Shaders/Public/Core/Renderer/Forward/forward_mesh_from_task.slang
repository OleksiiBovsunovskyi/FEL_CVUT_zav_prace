import GPUTypes;
import mesh_vertex;
import SphereVisibilityTest;
import GPURendererConstants;
import common_mesh;
import forward_meshlet;

[[vk_push_constant]] ConstantBuffer<GPUForwardMeshDrawPush> pc;

[shader("mesh")]
[numthreads(MESH_GROUP_SIZE, 1, 1)]
[outputtopology("triangle")]
void meshMain(
    uint  groupId : SV_GroupID,
    uint  laneId  : SV_GroupIndex,
    in payload MeshletTaskPayload payload,
    out vertices MeshVertex verts[MAX_VERTICES],
    out indices  uint3      tris[MAX_TRIANGLES])
{
    const GPUDrawData draw = pc.draw.drawData[payload.drawId];
    const uint meshletIndex = payload.meshletIndices[groupId];

    const float4x4 modelToWorld = pc.draw.instances[draw.instanceIndex].unpackTransform();
    const Mesh mesh = draw.mesh[0];
    const Meshlet meshlet = mesh.meshlets[meshletIndex];
    const float4 meshletSphere = worldSphere(modelToWorld, meshlet.unpackBoundingSphere(mesh.grid));

    const ForwardMeshlet forward = ForwardMeshlet(pc.draw.frame, mesh, meshletIndex, draw.instanceIndex,
                                                  modelToWorld, meshletSphere);
    SetMeshOutputCounts(forward.vertexCount(), forward.triangleCount());
    for (uint i = laneId; i < forward.vertexCount(); i += MESH_GROUP_SIZE)
        verts[i] = forward.vertex(i);
    for (uint i = laneId; i < forward.triangleCount(); i += MESH_GROUP_SIZE)
        tris[i] = forward.triangle(i);
}
