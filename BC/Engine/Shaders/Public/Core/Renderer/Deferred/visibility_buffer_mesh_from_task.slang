import GPUVisibilityPass;
import GPURendererConstants;
import GPUFrame;
import GPUDraw;
import visibility_buffer_vertex;
import common_mesh;
import meshlet_geometry;

[[vk_push_constant]] GPUVisibilityPassPush pc;

[shader("mesh")]
[numthreads(MESH_GROUP_SIZE, 1, 1)]
[outputtopology("triangle")]
void meshMain(uint  groupId : SV_GroupID,
              uint  laneId  : SV_GroupIndex,
              in payload MeshletTaskPayload payload,
              out vertices   VisVertex   verts[MAX_VERTICES],
              out indices    uint3       tris[MAX_TRIANGLES],
              out primitives VisTriangle prims[MAX_TRIANGLES]) {
    const uint drawId       = payload.drawId;
    const uint meshletIndex = payload.meshletIndices[groupId];
    const GPUDrawData draw  = pc.draw.drawData[drawId];

    const float4x4 model = pc.draw.instances[draw.instanceIndex].unpackTransform();
    const Mesh mesh = draw.mesh[0];
    const Meshlet meshlet = mesh.meshlets[meshletIndex];
    const float4x4 mvp = mul(pc.draw.frame->camera.viewProj, model);

    SetMeshOutputCounts(meshlet.vertexCount, meshlet.triangleCount);
    for (uint i = laneId; i < meshlet.vertexCount; i += MESH_GROUP_SIZE)
        verts[i] = visibilityVertex(mesh, meshlet, mvp, drawId, meshletIndex, i);
    for (uint i = laneId; i < meshlet.triangleCount; i += MESH_GROUP_SIZE) {
        tris[i] = getMeshletTriangle(mesh, meshlet, i);
        prims[i].triangleIndex = i;
    }
}
